#include "loader/fih_reader.hpp"
#include "loader/pfs_reader.hpp"
#include "loader/pkg_reader.hpp"
#include "loader/binary.hpp"
#include "loader/data_first_pfs.hpp"
#include <QCryptographicHash>

QByteArray readFihExecutable(QFile& file,QJsonObject& report) {
    using namespace binary;
    const auto header=read(file,0,256);
    require(header.startsWith(QByteArray::fromHex("7f464948")),"Magic FIH inválido");
    const U version=le(header,6,2), pfsOffset=le(header,0x10,8), pfsSize=le(header,0x18,8),
        super=le(header,0x20,8), cnt=le(header,0x58,8), flags=le(header,5,1);
    report["fihHeader"]=QJsonObject{{"version",int(version)},{"signedByte",int(flags)},{"pfsOffset",double(pfsOffset)},
        {"pfsSize",double(pfsSize)},{"superblockOffset",double(super)},{"cntOffset",double(cnt)}};
    report["platformProfile"]="PS5 FIH (estrutura; autenticidade não verificada)";
    report["fihHeaderSha256"]=QString::fromLatin1(QCryptographicHash::hash(header,QCryptographicHash::Sha256).toHex());
    require(pfsOffset>=256 && pfsOffset<=U(file.size()) && pfsSize>=1024 && pfsSize<=U(file.size())-pfsOffset &&
        cnt<U(file.size()),"Intervalos do cabeçalho FIH inválidos/truncados");
    report["fihStructureRead"]=true;
    report["protectedContent"]=flags!=0;
    if(cnt) readPkgExecutable(file,report,cnt,U(file.size())-cnt,false);
    report["protectedContent"]=flags!=0;
    require(flags==0,"FIH marcado como retail/protegido: PFS não acessível sem informações indisponíveis; sem descriptografia");
    if(super>=pfsOffset && super-pfsOffset<=pfsSize && 1024<=pfsSize-(super-pfsOffset) && super!=pfsOffset)
        return readDataFirstPfs(file,pfsOffset,pfsSize,super,report);
    return readPfsExecutable(file,pfsOffset,pfsSize,report);
}
