#include "loader/data_first_pfs.hpp"
#include "loader/binary.hpp"
#include "loader/naps_reader.hpp"
#include <QJsonArray>
#include <QSet>
#include <array>
#include <vector>
#include <algorithm>
#include <functional>

QByteArray readDataFirstPfs(QFile& file,quint64 base,quint64 size,quint64 superblock,QJsonObject& report) {
    using namespace binary;
    require(base<=U(file.size()) && size<=U(file.size())-base && superblock>=base &&
        superblock-base<=size && 1024<=size-(superblock-base),"Superbloco PFS fora da região declarada");
    auto range=[&](U offset,U bytes){require(offset<=size && bytes<=size-offset,"Referência PFS externo fora da imagem");return read(file,base+offset,bytes);};
    const auto header=range(superblock-base,1024);
    require(le(header,8,8)==20130315,"Magic do superbloco PFS externo ausente");
    const U version=le(header,0,8), mode=le(header,0x1c,2),block=le(header,0x20,4),
        count=le(header,0x30,8),tableBlock=le(header,0xd8,8),tableBlocks=le(header,0x40,8);
    require((version==1 || version==2) && block>=4096 && block<=65536 && !(block&(block-1)) && count>0 && count<=65536 &&
        tableBlocks>0 && tableBlocks<=128 && tableBlock<size/block && tableBlocks<=size/block-tableBlock,"Geometria PFS externo inválida");
    const auto seed=header.mid(0x370,16);
    const bool explicitlyPlain=seed==QByteArray("PPRPLAIN-NOAUTH!",16);
    report["pfsHeader"]=QJsonObject{{"version",int(version)},{"mode",int(mode)},{"blockSize",double(block)},
        {"inodes",double(count)},{"inodeTableBlock",double(tableBlock)},{"superblockOffset",double(superblock)}};
    report["pfsRecognized"]=true;
    report["pfsStorageMode"]=explicitlyPlain?"PPRPLAIN-NOAUTH: armazenamento explicitamente plaintext":"Conforme flags PFS";
    require(!(mode&4) || explicitlyPlain,"PFS externo marcado criptografado sem marcador plaintext; conteúdo não acessível");
    require(!(mode&~U(15)),"Flags PFS externo não suportadas");
    const bool signedMode=mode&1,wide=mode&2;
    const U inodeSize=signedMode?(wide?0x310:0x2c8):(wide?0x100:0xa8),stride=signedMode?(wide?40:36):(wide?8:4),
        pointerOffset=wide?0x68:0x64,skip=signedMode?32:0,perBlock=block/inodeSize;
    require(count<=tableBlocks*perBlock,"Tabela de inodes externa incompleta");
    const auto table=range(tableBlock*block,tableBlocks*block);
    struct Node{U mode,size,flags;std::array<U,12> direct;std::array<U,5> indirect;};
    std::vector<Node> nodes;
    for(U i=0;i<count;++i) {
        const U p=(i/perBlock)*block+(i%perBlock)*inodeSize;
        Node node{};node.mode=le(table,p,2);node.flags=le(table,p+4,4);node.size=le(table,p+8,8);
        for(U j=0;j<17;++j) {
            const U value=le(table,p+pointerOffset+j*stride+skip,wide?8:4);
            if(j<12)node.direct[j]=value;else node.indirect[j-12]=value;
        }
        nodes.push_back(node);
    }
    std::vector<std::vector<U>> cached(count);
    auto blockList=[&](U index)->const std::vector<U>& {
        require(index<count,"Inode externo fora da tabela");
        auto& output=cached[index];
        if(!output.empty() || !nodes[index].size)return output;
        const auto& node=nodes[index];
        // In data-first PS5 images, size at +8 is the stored stream length.
        // Flag bit 0 also appears on naps_pkg_layout.dat; decoding is selected
        // from NAPS, not inferred from this flag as in classic PFSC layouts.
        require(node.size<=size,"Inode PFS externo maior que a região");
        const U needed=(node.size+block-1)/block;
        require(needed<=1000000,"Lista de blocos externa excede limite");
        auto append=[&](U b){require(b<size/block,"Ponteiro de bloco PFS externo inválido");output.push_back(b);};
        for(auto b:node.direct)if(output.size()<needed)append(b);
        QSet<U> visited;
        std::function<void(U,int)> walk=[&](U b,int depth){
            require(b<size/block && !visited.contains(b),"Referência indireta PFS inválida/cíclica");visited.insert(b);
            require(visited.size()<=100000,"Metadados indiretos PFS acima do limite");
            const auto pointers=range(b*block,block);
            for(U i=0;i<block/stride && output.size()<needed;++i) {
                const U child=le(pointers,i*stride+skip,wide?8:4);
                if(depth)walk(child,depth-1);else append(child);
            }
        };
        for(int level=0;level<3 && output.size()<needed;++level)walk(node.indirect[level],level);
        require(output.size()==needed,"Arquivo PFS exige indireção não suportada");
        return output;
    };
    auto readFile=[&](U index,U offset,U bytes){
        require(index<count && offset<=nodes[index].size && bytes<=nodes[index].size-offset && bytes<=64*1024*1024,
            "Leitura de arquivo PFS externo fora dos limites");
        const auto& blocks=blockList(index);
        QByteArray result;result.reserve(qsizetype(bytes));
        while(U(result.size())<bytes) {
            const U pos=offset+U(result.size()),b=pos/block,within=pos%block,n=std::min(block-within,bytes-U(result.size()));
            require(b<blocks.size(),"Arquivo externo sem bloco necessário");
            result+=range(blocks[b]*block+within,n);
        }
        return result;
    };
    struct Entry{U inode,type;QString name;};
    auto directory=[&](U index){
        require(index<count && (nodes[index].mode&0xf000)==0x4000 && nodes[index].size<=8*1024*1024,"Diretório externo inválido");
        const auto data=readFile(index,0,nodes[index].size);
        std::vector<Entry> entries;
        for(U p=0;p<U(data.size());) {
            require(U(data.size())-p>=16,"Diretório externo truncado");
            const U inode=le(data,p,4),type=le(data,p+4,4),n=le(data,p+8,4),record=le(data,p+12,4);
            if(!inode && !type && !n && !record){p=std::min(U(data.size()),((p/block)+1)*block);continue;}
            require(inode<count && record>=16 && record<=4096 && record<=U(data.size())-p && n>0 && n<=record-16,"Dirent externo inválido");
            auto raw=data.mid(p+16,n);auto zero=raw.indexOf('\0');if(zero>=0)raw.truncate(zero);
            require(!raw.isEmpty() && !raw.contains('/') && !raw.contains('\\') && !raw.contains(':'),"Nome externo inválido");
            entries.push_back({inode,type,QString::fromUtf8(raw)});p+=record;
            require(entries.size()<=65536,"Diretório externo acima do limite");
        }
        return entries;
    };
    U root=count;
    for(const auto& e:directory(0))if(e.type==3 && e.name=="uroot"){require(root==count,"uroot externo ambíguo");root=e.inode;}
    require(root<count,"uroot externo ausente");
    U executable=count,image=count,naps=count;
    QJsonArray listing;
    for(const auto& e:directory(root)) {
        listing.append(QJsonObject{{"name",e.name},{"inode",double(e.inode)},{"size",double(nodes[e.inode].size)},
            {"flags",double(nodes[e.inode].flags)}});
        if(e.type!=2)continue;
        if(e.name=="eboot.bin"){require(executable==count,"eboot externo ambíguo");executable=e.inode;}
        if(e.name=="pfs_image.dat"){require(image==count,"Imagem interna ambígua");image=e.inode;}
        if(e.name=="naps_pkg_layout.dat"){require(naps==count,"Layout NAPS ambíguo");naps=e.inode;}
    }
    report["pfsRootEntries"]=listing;
    report["pfsDirectoriesRead"]=true;
    report["pfsIntegrity"]="Digests e assinaturas não verificados; nenhuma operação de criptografia";
    if(executable<count) {
        report["executableLocated"]=true;
        return readFile(executable,0,nodes[executable].size);
    }
    require(image<count && naps<count,"PFS externo não contém eboot nem par pfs_image.dat/NAPS acessível");
    require(nodes[naps].size<=16*1024*1024,"Layout NAPS acima do limite");
    const auto layout=readFile(naps,0,nodes[naps].size);
    return readNapsExecutable(layout,nodes[image].size,[&](U offset,U bytes){return readFile(image,offset,bytes);},report);
}
