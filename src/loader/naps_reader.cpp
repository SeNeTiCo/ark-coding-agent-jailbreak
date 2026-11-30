#include "loader/naps_reader.hpp"
#include "loader/binary.hpp"
#include <QCoreApplication>
#include <QProcess>
#include <QJsonArray>
#include <algorithm>
#include <vector>
#include <QSet>
#include <QCryptographicHash>
#include <QProcessEnvironment>
#include <QFileInfo>

namespace {
using namespace binary;
constexpr U Unit=0x40000;
struct Boundary{U position;int kind;};
struct Block{U logical,stored,packed,size;bool compressed;U flags,split;};
QByteArray decompress(const QByteArray& input,U size,U flags,U split) {
    QByteArray message;
    for(U value:{size,flags,split,U(input.size())})for(int b=0;b<4;++b)message.append(char(value>>(8*b)));
    message+=input;
    QProcess process;
    const auto helperDir=QCoreApplication::applicationDirPath()+"/kraken";
    process.setProgram(helperDir+"/ark-kraken-worker.exe");
    auto environment=QProcessEnvironment::systemEnvironment();
    // A local runtime may be bundled with this isolated decoder; the launcher remains C++.
    if(QFileInfo::exists(helperDir+"/runtime/host"))environment.insert("DOTNET_ROOT_X64",helperDir+"/runtime");
    environment.insert("DOTNET_CLI_TELEMETRY_OPTOUT","1");
    process.setProcessEnvironment(environment);
    process.start();
    require(process.waitForStarted(2000),"Decoder Kraken separado não encontrado ou não iniciou");
    require(process.write(message)==message.size(),"Falha ao enviar bloco ao decoder Kraken");
    process.closeWriteChannel();
    if(!process.waitForFinished(3000)) {
        process.kill(); process.waitForFinished(1000);
        throw std::runtime_error("Decoder Kraken excedeu limite de 3 segundos por bloco");
    }
    if(process.exitStatus()!=QProcess::NormalExit || process.exitCode()!=0)
        throw std::runtime_error(QString("Decoder Kraken: status %1, saída %2; flags 0x%3, split %4, bytes %5 -> %6; %7")
            .arg(int(process.exitStatus())).arg(process.exitCode()).arg(QString::number(flags,16)).arg(split).arg(input.size()).arg(size)
            .arg(QString::fromUtf8(process.readAllStandardError().left(2048))).toStdString());
    const auto output=process.readAllStandardOutput();
    require(U(output.size())==size,"Decoder Kraken retornou tamanho diferente do esperado");
    return output;
}
}

QByteArray readNapsExecutable(const QByteArray& layout,quint64 storedSize,LogicalRead stored,QJsonObject& report) {
    using namespace binary;
    const U a=le(layout,0,8), b=le(layout,8,8), fileCount=(a&0xffffff)+1,
        unitCount=(a>>32)&0xffffff, outerCount=b&0xffffff, recordCount=((b>>24)&0xffffff)+2;
    require(fileCount<=1000000 && unitCount<=1000000 && recordCount<=1200000,"NAPS excede limites de contagem");
    const U first=16+outerCount*8+((a>>28)&15)*8, end=first+fileCount*6;
    require(end<=U(layout.size()),"Tabela de limites NAPS truncada");
    std::vector<Boundary> boundaries;
    for(U p=first;p<end;p+=6)boundaries.push_back({le(layout,p,5),int(le(layout,p+5,1))});
    std::stable_sort(boundaries.begin(),boundaries.end(),[](auto x,auto y){return x.position<y.position;});
    U mount=0;
    for(auto point:boundaries)if(point.kind==0x40)mount=point.position;
    require(mount>0 && mount<=0x100000000000ULL,"Tamanho lógico NAPS ausente/fora do limite");
    auto nextBoundary=[&](U pos){
        const auto it=std::upper_bound(boundaries.begin(),boundaries.end(),pos,[](U p,auto item){return p<item.position;});
        return it==boundaries.end()?mount:std::min(mount,it->position);
    };
    auto sparseAt=[&](U pos){
        const auto it=std::lower_bound(boundaries.begin(),boundaries.end(),pos,[](auto item,U p){return item.position<p;});
        return it!=boundaries.end() && it->position==pos && it->kind==0x40;
    };
    std::vector<Block> blocks;
    U validPlacement=0;
    std::vector<U> placements;
    for(U ends:{end,(end+15)&~U(15)}) {
        const U start=(ends+((unitCount+8)>>3)*10+7)&~U(7);
        if(std::find(placements.begin(),placements.end(),start)!=placements.end())continue;
        placements.push_back(start);
        if(start>U(layout.size()) || recordCount*9>U(layout.size())-start)continue;
        struct Record{bool base;U offset,run;bool kraken;U flags,split;};
        std::vector<Record> records;
        for(U i=0;i<recordCount;++i) {
            const U low=le(layout,start+i*9,8),high=le(layout,start+i*9+8,1);
            records.push_back({bool((low>>18)&1),low&0x3ffff,((low>>49)&0x7fff)|(high<<15),
                bool((low>>57)&1),((low>>56)&7)|(((low>>59)&15)<<4),((low>>38)&0x1ffff)+1});
        }
        bool valid=true;
        U logical=0,physical=0;
        std::vector<Block> candidate;
        auto sparse=[&]{
            while(logical<mount && sparseAt(logical)) {
                const U length=std::min(Unit,nextBoundary(logical)-logical);
                if(!length){valid=false;return;}
                candidate.push_back({logical,0,0,length,false,0,0});logical+=length;
            }
        };
        for(U i=0;i<records.size() && logical<mount;++i) {
            const auto rec=records[i];
            if(rec.base) {
                if(i+1>=records.size() || records[i+1].base){valid=false;break;}
                physical=(rec.run/2)*Unit+records[i+1].offset;
                continue;
            }
            sparse();
            if(!valid || logical>=mount || i+1>=records.size())break;
            const U length=std::min(Unit,nextBoundary(logical)-logical);
            U packed=(records[i+1].offset+Unit-rec.offset)%Unit;
            if(!packed)packed=Unit;
            if(!length || physical>storedSize || packed>storedSize-physical){valid=false;break;}
            candidate.push_back({logical,physical,packed,length,rec.kraken || packed!=length,rec.flags,rec.split});
            logical+=length;physical+=packed;
            if(candidate.size()>1200000){valid=false;break;}
        }
        sparse();
        if(valid && logical==mount) {
            require(blocks.empty(),"Duas tabelas NAPS válidas: mapeamento ambíguo");
            blocks=std::move(candidate);validPlacement=start;
        }
    }
    require(!blocks.empty(),"Nenhum mapeamento NAPS cobre a imagem lógica com referências válidas");
    report["napsHeader"]=QJsonObject{{"fileBoundaries",double(fileCount)},{"unitCount",double(unitCount)},
        {"recordCount",double(recordCount)},{"mountBytes",double(mount)},{"tableOffset",double(validPlacement)}};
    report["napsMapValidated"]=true;
    report["krakenDecoder"]=QJsonObject{{"repository","https://github.com/SvenGDK/LibProsperoPKG"},
        {"commit","748eabf1b7d17819528cabf367d8e27109d8fce3"},{"license","GPL-3.0-or-later"},
        {"mode","Unmodified managed decoder in a separate bounded process"}};
    U bytesRead=0, decodedBlocks=0;
    QJsonArray blockEvidence;
    U cached=~U(0);
    QByteArray cache;
    auto logicalRead=[&](U position,U size) {
        require(position<=mount && size<=mount-position && size<=64*1024*1024,"Leitura lógica NAPS fora da imagem/limite");
        require(bytesRead+size<=128*1024*1024,"Limite agregado NAPS de 128 MiB atingido");bytesRead+=size;
        QByteArray output;output.reserve(qsizetype(size));
        while(U(output.size())<size) {
            const U current=position+U(output.size());
            auto it=std::upper_bound(blocks.begin(),blocks.end(),current,[](U p,const Block& item){return p<item.logical;});
            require(it!=blocks.begin(),"Bloco lógico NAPS ausente");--it;
            require(current-it->logical<it->size,"Lacuna no mapeamento NAPS");
            const U index=U(it-blocks.begin());
            if(cached!=index) {
                if(!it->packed)cache=QByteArray(qsizetype(it->size),'\0');
                else {
                    const auto packed=stored(it->stored,it->packed);
                    report["napsCurrentBlock"]=QJsonObject{{"logical",double(it->logical)},{"stored",double(it->stored)},
                        {"packed",double(it->packed)},{"unpacked",double(it->size)},{"flags",int(it->flags)},{"split",int(it->split)}};
                    cache=it->compressed?decompress(packed,it->size,it->flags,it->split):packed;
                    if(it->compressed) {
                        ++decodedBlocks;
                        blockEvidence.append(QJsonObject{{"logical",double(it->logical)},
                            {"inputBytes",packed.size()},{"outputBytes",cache.size()},
                            {"inputSha256",QString::fromLatin1(QCryptographicHash::hash(packed,QCryptographicHash::Sha256).toHex())},
                            {"outputSha256",QString::fromLatin1(QCryptographicHash::hash(cache,QCryptographicHash::Sha256).toHex())}});
                        report["krakenBlocksDecoded"]=double(decodedBlocks);
                        report["krakenBlockEvidence"]=blockEvidence;
                    }
                }
                cached=index;
            }
            const U within=current-it->logical,n=std::min(size-U(output.size()),it->size-within);
            output+=cache.mid(qsizetype(within),qsizetype(n));
        }
        return output;
    };
    U lastBoundary=0;
    for(const auto point:boundaries)if(point.position<mount)lastBoundary=std::max(lastBoundary,point.position);
    auto tailBlock=std::upper_bound(blocks.begin(),blocks.end(),lastBoundary,[](U p,const Block& item){return p<item.logical;});
    require(tailBlock!=blocks.begin(),"Cauda de metadados NAPS ausente");--tailBlock;
    const U tailBase=tailBlock->logical;
    require(mount-tailBase<=32*1024*1024,"Cauda de metadados NAPS acima de 32 MiB");
    const auto tail=logicalRead(tailBase,mount-tailBase);
    U super=~U(0);
    for(U p=0;p+0x400<=U(tail.size());p+=0x10000) {
        if(le(tail,p,8)==2 && le(tail,p+8,8)==20130315 && le(tail,p+0x20,4)>0 &&
            le(tail,p+0x38,8)<=mount/le(tail,p+0x20,4) && le(tail,p+0x38,8)*le(tail,p+0x20,4)==mount) {
            require(super==~U(0),"Mais de um superbloco PFS interno válido");super=p;
        }
    }
    require(super!=~U(0),"Superbloco PFS interno não localizado na cauda declarada pelo NAPS");
    const U block=le(tail,super+0x20,4),count=le(tail,super+0x30,8),mode=le(tail,super+0x1c,2);
    require(block>=4096 && block<=65536 && !(block&(block-1)) && count>0 && count<=65536 && (mode&0x13)==0x10,
        "Geometria/inodes PFS interno não suportados");
    struct Node{U mode,size,address;};
    std::vector<Node> nodes;
    for(U i=0;i<count;++i) {
        const U p=super+block+(i/(block/0xa8))*block+(i%(block/0xa8))*0xa8;
        nodes.push_back({le(tail,p,2),le(tail,p+8,8),le(tail,p+0x60,8)});
    }
    struct Entry{U inode,type;QString name;};
    auto directory=[&](U inode) {
        require(inode<count && (nodes[inode].mode&0xf000)==0x4000 && nodes[inode].size<=8*1024*1024,"Diretório PFS interno inválido");
        const auto data=logicalRead(nodes[inode].address,nodes[inode].size);
        std::vector<Entry> entries;
        for(U p=0;p<U(data.size());) {
            require(U(data.size())-p>=16,"Dirent PFS interno truncado");
            const U child=le(data,p,4),type=le(data,p+4,4),n=le(data,p+8,4),size=le(data,p+12,4);
            if(!child && !type && !n && !size) {p=std::min(U(data.size()),((p/block)+1)*block);continue;}
            require(size>=16 && size<=4096 && size<=U(data.size())-p && n>0 && n<=size-16 && child<count,"Dirent PFS interno inválido");
            auto name=data.mid(p+16,n);const auto zero=name.indexOf('\0');if(zero>=0)name.truncate(zero);
            require(!name.isEmpty() && !name.contains('/') && !name.contains('\\') && !name.contains(':'),"Nome PFS interno inválido");
            entries.push_back({child,type,QString::fromUtf8(name)});p+=size;
            require(entries.size()<=65536,"Diretório interno acima do limite");
        }
        return entries;
    };
    U root=count;
    for(const auto& e:directory(0))if(e.name=="uroot" && e.type==3){require(root==count,"uroot interno ambíguo");root=e.inode;}
    require(root<count,"uroot interno não encontrado");
    U executable=count;
    QJsonArray listing;
    for(const auto& e:directory(root)) {
        listing.append(QJsonObject{{"name",e.name},{"inode",double(e.inode)},{"type",int(e.type)}});
        if(e.name=="eboot.bin" && e.type==2){require(executable==count,"eboot interno ambíguo");executable=e.inode;}
    }
    report["innerPfsRootEntries"]=listing;
    report["innerPfsStructureRead"]=true;
    require(executable<count && (nodes[executable].mode&0xf000)==0x8000,"eboot.bin interno ausente ou não regular");
    report["innerExecutableLogicalOffset"]=double(nodes[executable].address);
    report["innerExecutableBytes"]=double(nodes[executable].size);
    report["executableLocated"]=true;
    const auto bytes=logicalRead(nodes[executable].address,nodes[executable].size);
    report["krakenBlocksDecoded"]=double(decodedBlocks);
    report["napsBytesRead"]=double(bytesRead);
    return bytes;
}
