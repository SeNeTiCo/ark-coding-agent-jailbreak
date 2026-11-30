#include "loader/self_reader.hpp"
#include "loader/binary.hpp"
#include <QJsonArray>
#include <QCryptographicHash>
#include <vector>
#include <algorithm>

QByteArray readSelfElf(const QByteArray& input, QJsonObject& report) {
    using namespace binary;
    const U magic=le(input,0,4);
    require(magic==0xeef51454 || magic==0x1d3d154f, "Magic SELF desconhecido");
    report["selfPlatformProfile"]=magic==0xeef51454 ? "PS5 SELF" : "SELF compatível PS4; não exclui dumps PS5";
    report["formatRecognized"]=true;
    report["selfSha256"]=QString::fromLatin1(QCryptographicHash::hash(input,QCryptographicHash::Sha256).toHex());
    const U headerSize=le(input,12,2), metadataSize=le(input,14,2), fileSize=le(input,16,8), count=le(input,24,2);
    report["selfHeader"]=QJsonObject{{"version",int(le(input,4,1))},{"mode",int(le(input,5,1))},
        {"headerSize",double(headerSize)},{"metadataSize",double(metadataSize)},{"declaredFileSize",double(fileSize)},{"entries",int(count)}};
    require(le(input,6,1)==1 && fileSize<=U(input.size()) && fileSize>=32 && count<=256 && headerSize>=32+count*32 &&
        headerSize<=fileSize && metadataSize<=fileSize-headerSize, "Cabeçalho SELF inválido/truncado");
    const U elfOffset=32+count*32;
    require(elfOffset+64<=headerSize && input.mid(elfOffset,4)==QByteArray::fromHex("7f454c46"), "Cabeçalho ELF embutido não acessível");
    const auto elf=input.mid(qsizetype(elfOffset),qsizetype(headerSize-elfOffset));
    require(le(elf,4,1)==2 && le(elf,5,1)==1, "SELF não contém ELF64 little-endian");
    report["selfEmbeddedMachine"]=int(le(elf,18,2));
    report["selfEmbeddedEntryPoint"]="0x"+QString::number(le(elf,24,8),16);
    const U phoff=le(elf,32,8), stride=le(elf,54,2), num=le(elf,56,2);
    require(stride==56 && num>0 && num<=256 && phoff>=64 && phoff<=U(elf.size()) && num*stride<=U(elf.size())-phoff,
        "Tabela de program headers SELF inválida");
    struct Record { U properties,offset,size,plain; };
    std::vector<Record> records;
    QJsonArray listing;
    bool protectedContent=false, compressed=false;
    for (U i=0;i<count;++i) {
        const U p=32+i*32;
        Record r{le(input,p,8),le(input,p+8,8),le(input,p+16,8),le(input,p+24,8)};
        require(r.offset<=fileSize && r.size<=fileSize-r.offset, "Segmento SELF fora do arquivo");
        protectedContent|=bool(r.properties&2);
        compressed|=bool(r.properties&8);
        listing.append(QJsonObject{{"properties","0x"+QString::number(r.properties,16)},{"elfSegmentIndex",int((r.properties>>20)&0xffff)},
            {"offset",double(r.offset)},{"storedBytes",double(r.size)},{"plainBytes",double(r.plain)},
            {"encrypted",bool(r.properties&2)},{"compressed",bool(r.properties&8)}});
        records.push_back(r);
    }
    report["selfEntries"]=listing;
    report["selfMetadataDeclaredBytes"]=double(metadataSize);
    const U extraOffset=(elfOffset+phoff+num*stride+15)&~U(15);
    if(extraOffset<=headerSize && 64<=headerSize-extraOffset) {
        report["selfAccessibleExtraInfo"]=QJsonObject{{"offset",double(extraOffset)},
            {"authId","0x"+QString::number(le(input,extraOffset,8),16)},
            {"type","0x"+QString::number(le(input,extraOffset+8,8),16)},
            {"appVersion","0x"+QString::number(le(input,extraOffset+16,8),16)},
            {"firmwareVersion","0x"+QString::number(le(input,extraOffset+24,8),16)}};
    }
    report["selfHeaderRead"]=true;
    report["protectedContent"]=protectedContent;
    require(!protectedContent,"SELF contém segmentos criptografados; informações/chaves indisponíveis; nenhuma descriptografia realizada");
    require(!compressed,"SELF contém compressão não implementada; cabeçalhos foram reconhecidos");
    U outputSize=phoff+num*stride;
    for(U i=0;i<num;++i) {
        const U p=phoff+i*stride;
        if(le(elf,p,4)!=1)continue;
        const U dest=le(elf,p+8,8), size=le(elf,p+32,8);
        require(dest<=64*1024*1024 && size<=64*1024*1024-dest,"ELF reconstruído excede limite");
        outputSize=std::max(outputSize,dest+size);
    }
    QByteArray output(qsizetype(outputSize),'\0');
    std::copy_n(elf.constData(),qsizetype(phoff+num*stride),output.data());
    for(U i=0;i<num;++i) {
        const U p=phoff+i*stride;
        if(le(elf,p,4)!=1 || !le(elf,p+32,8))continue;
        const U dest=le(elf,p+8,8), size=le(elf,p+32,8);
        const Record* found=nullptr;
        for(const auto& r:records)if((r.properties&0x800) && ((r.properties>>20)&0xffff)==i) {
            require(!found,"Múltiplas entradas SELF para o mesmo segmento: layout não suportado"); found=&r;
        }
        require(found && found->size==size && found->plain==size,"Segmento ELF sem correspondência SELF plaintext completa");
        if(dest<phoff+num*stride) {
            const U overlap=std::min(size,phoff+num*stride-dest);
            require(input.mid(found->offset,overlap)==output.mid(dest,overlap),"Segmento SELF contradiz o cabeçalho ELF embutido");
        }
        std::copy_n(input.constData()+found->offset,qsizetype(size),output.data()+dest);
    }
    report["selfReconstructedElf"]=true;
    report["selfSignatureValidation"]="Não realizada; reconhecimento estrutural não valida autenticidade";
    return output;
}
