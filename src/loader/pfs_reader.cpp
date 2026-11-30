#include "loader/pfs_reader.hpp"
#include "loader/binary.hpp"
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>
#include <algorithm>
#include <functional>

QByteArray readPfsExecutable(QFile& file, quint64 base, quint64 length, QJsonObject& report) {
    using namespace binary;
    auto range=[&](U offset,U size) {
        require(offset<=length && size<=length-offset,"Referência PFS fora da imagem");
        return read(file,base+offset,size);
    };
    require(base<=U(file.size()) && length<=U(file.size())-base,"Imagem PFS fora do arquivo");
    const auto header=range(0,1024);
    require(le(header,8,8)==20130315,"Magic PFS ausente");
    const U version=le(header,0,8), mode=le(header,0x1c,2), block=le(header,0x20,4),
        count=le(header,0x30,8), blocks=le(header,0x38,8), inodeBlocks=le(header,0x40,8);
    report["pfsHeader"]=QJsonObject{{"version",int(version)},{"mode",int(mode)},{"blockSize",double(block)},
        {"inodes",double(count)},{"totalBlocks",double(blocks)},{"inodeBlocks",double(inodeBlocks)}};
    report["pfsRecognized"]=true;
    report["pfsPlatformProfile"]=version==2?"PS5 PFS v2":version==1?"PS4 PFS v1":"Desconhecido";
    require(version==1 || version==2,"Versão PFS não suportada");
    require(block>=4096 && block<=65536 && !(block&(block-1)) && count>0 && count<=65536 &&
        blocks>0 && blocks<=length/block && inodeBlocks>0 && inodeBlocks<blocks && le(header,0x28,8)==1,"Geometria PFS inválida/truncada");
    require(!(mode&4),"PFS criptografado: conteúdo não acessível sem informações indisponíveis; nenhuma descriptografia realizada");
    require(!(mode&~U(15)),"Flags PFS desconhecidas");
    const bool signedMode=mode&1, wide=mode&2;
    require(!wide || signedMode,"Inodes PFS não assinados de 64 bits não suportados");
    const U inodeSize=signedMode?(wide?0x310:0x2c8):0xa8;
    const U perBlock=block/inodeSize;
    require(count<=inodeBlocks*perBlock,"Tabela de inodes PFS incompleta");
    report["pfsIntegrity"]="Assinaturas/digests não verificados; leitura estrutural apenas";
    U totalRead=0;
    auto payload=[&](U index) {
        require(index<count,"Referência de inode PFS inválida");
        const U inodeOffset=block+(index/perBlock)*block+(index%perBlock)*inodeSize;
        const auto node=range(inodeOffset,inodeSize);
        const U size=le(node,8,8), flags=le(node,4,4), allocated=le(node,0x60,4);
        require(!(flags&1),"Arquivo PFS comprimido/PFSC: leitura lógica ainda não implementada");
        require(size<=64*1024*1024 && size<=12*block,"Arquivo PFS exige blocos indiretos ou excede o limite preliminar");
        const U needed=(size+block-1)/block;
        require(allocated>=needed,"Contagem de blocos do inode PFS inconsistente");
        require(totalRead+size<=64*1024*1024,"Limite agregado de leitura PFS atingido");
        totalRead+=size;
        QByteArray bytes; bytes.reserve(qsizetype(size));
        QSet<U> used;
        for(U i=0;i<needed;++i) {
            const U p=signedMode ? (wide?0x68:0x64)+i*(wide?40:36)+32 : 0x64+i*4;
            const U location=le(node,p,wide?8:4);
            require(location>inodeBlocks && location<blocks && !used.contains(location),"Bloco de dados PFS inválido/repetido");
            used.insert(location);
            bytes+=range(location*block,std::min(block,size-U(bytes.size())));
        }
        return std::pair<U,QByteArray>{le(node,0,2),bytes};
    };
    struct Dirent { U inode,type; QString name; };
    auto directory=[&](U inode) {
        const auto [modeValue,bytes]=payload(inode);
        require((modeValue&0xf000)==0x4000,"Inode PFS não é diretório");
        std::vector<Dirent> entries;
        for(U p=0;p<U(bytes.size());) {
            require(U(bytes.size())-p>=16,"Entrada de diretório PFS truncada");
            const U target=le(bytes,p,4), type=le(bytes,p+4,4), n=le(bytes,p+8,4), stride=le(bytes,p+12,4);
            if(!target && !type && !n && !stride)break;
            require(stride>=24 && stride%8==0 && stride<=U(bytes.size())-p && n>0 && n<=255 && n<=stride-16 && target<count,
                "Referência/tamanho de diretório PFS inválido");
            const auto rawName=bytes.mid(p+16,n);
            require(!rawName.contains('\0') && !rawName.contains('/') && !rawName.contains('\\'),"Nome de diretório PFS inválido");
            entries.push_back({target,type,QString::fromUtf8(rawName)});
            require(entries.size()<=4096,"Diretório PFS excede limite");
            p+=stride;
        }
        return entries;
    };
    const auto super=directory(0);
    U root=count;
    for(const auto& e:super)if(e.name=="uroot") { require(root==count,"Mais de um uroot PFS"); root=e.inode; }
    require(root<count,"Diretório uroot PFS não encontrado");
    const auto entries=directory(root);
    QJsonArray listing;
    U executable=count;
    for(const auto& e:entries) {
        listing.append(QJsonObject{{"inode",double(e.inode)},{"type",int(e.type)},{"name",e.name}});
        if(e.name=="eboot.bin") { require(executable==count,"Executável PFS ambíguo"); executable=e.inode; }
        if(e.name=="pfs_image.dat") report["pfsNestedImage"]=true;
        if(e.name=="naps_pkg_layout.dat") report["pfsNapsLayoutPresent"]=true;
        if(e.name=="sce_sys" && e.type==3) {
            for(const auto& metadata:directory(e.inode))if(metadata.name=="param.json") {
                const auto [metadataMode,data]=payload(metadata.inode);
                const auto doc=QJsonDocument::fromJson(data);
                if(doc.isObject()) report["pfsMetadata"]=doc.object();
            }
        }
    }
    report["pfsRootEntries"]=listing;
    report["pfsDirectoriesRead"]=true;
    if(executable==count && report["pfsNestedImage"].toBool())
        throw std::runtime_error("PFS externo contém pfs_image.dat; mapeamento interno NAPS/Kraken ainda não implementado");
    require(executable<count,"eboot.bin ausente na raiz acessível do PFS");
    const auto [fileMode,result]=payload(executable);
    require((fileMode&0xf000)==0x8000,"eboot.bin PFS não é arquivo regular");
    report["pfsExecutableInode"]=double(executable);
    report["executableLocated"]=true;
    return result;
}
