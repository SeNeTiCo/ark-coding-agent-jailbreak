#include "loader/experiment.hpp"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QFile>
#include <QDir>
#include <QJsonDocument>
#include <QJsonArray>
#include <QTextStream>
int main(int argc,char**argv) {
    QCoreApplication app(argc,argv);
    if(argc!=3)return 2;
    const auto input=QString::fromLocal8Bit(argv[1]), reportDir=QString::fromLocal8Bit(argv[2]);
    QFile source(input);
    if(!source.open(QIODevice::ReadOnly))return 2;
    const auto bytes=source.readAll();
    const auto sha=QCryptographicHash::hash(bytes,QCryptographicHash::Sha256).toHex();
    if(sha!="41148c2c1cad1ea9e7cfde03e389fa918e3338e896d06167346de09adbdc8757")return 2;
    // Independent known bytes from the original release: MOV [RIP+0x1c5b5],RSP.
    // First PT_LOAD: file offset 0x4000, virtual address 0; entry 0x7c98.
    if(bytes.mid(0x4000+0x7c98,7)!=QByteArray::fromHex("488925b5c50100"))return 2;
    QDir().mkpath(reportDir);
    auto save=[&](QString name,QJsonObject report) {
        report["provenance"]=QJsonObject{{"repository","https://github.com/ps5-payload-dev/ftpsrv"},
            {"release","v0.22"},{"license","GPL-3.0-or-later"},{"sourceSha256",QString::fromLatin1(sha)}};
        QFile out(reportDir+"/"+name+".json");
        return out.open(QIODevice::WriteOnly) && out.write(QJsonDocument(report).toJson())>0;
    };
    const auto first=runExperiment(input,{1,5000,true,"Homebrew aberto PS5: ftpsrv v0.22; hash fixado"});
    const auto changes=first["memoryChanges"].toArray();
    const bool firstPass=first["instructionsExecuted"].toInt()==1 && first["initialExecution"].toBool() && changes.size()==1 &&
        changes[0].toObject()["address"].toString()=="0x424254" &&
        changes[0].toObject()["beforeBytes"].toString()=="0000000000000000" &&
        changes[0].toObject()["afterBytes"].toString()=="f0ff0000ff7f0000";
    const auto full=runExperiment(input,{1000,5000,true,"Homebrew aberto PS5: ftpsrv v0.22; hash fixado"});
    const bool fullPass=full["initialExecution"].toBool() && full["instructionsExecuted"].toInt()>1 &&
        full["stopReason"].toString().contains("Acesso inválido");
    const bool saved=save("ftpsrv-first-instruction",first) && save("ftpsrv-initial-run",full);
    QTextStream(stdout)<<"Original PS5 homebrew first instruction: "<<firstPass<<"; controlled run: "<<fullPass<<"\n";
    return firstPass && fullPass && saved?0:1;
}
