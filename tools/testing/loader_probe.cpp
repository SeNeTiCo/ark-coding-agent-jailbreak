#include "loader/experiment.hpp"
#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QTextStream>
int main(int argc,char** argv) {
    QCoreApplication app(argc,argv);
    if(argc<3)return 2;
    ExperimentLimits limits;
    limits.instructions=1000;
    limits.milliseconds=5000;
    if(argc>3)limits.inputCategory=QString::fromLocal8Bit(argv[3]);
    if(argc>4)limits.unicorn=QString::fromLocal8Bit(argv[4])!="reference";
    const auto result=runExperiment(QString::fromLocal8Bit(argv[1]),limits);
    const auto json=QJsonDocument(result).toJson(QJsonDocument::Indented);
    QFile out(QString::fromLocal8Bit(argv[2]));
    if(!out.open(QIODevice::WriteOnly)||out.write(json)!=json.size())return 2;
    QTextStream(stdout)<<"Format="<<result["format"].toString()<<" loaded="<<result["memoryLoaded"].toBool()
        <<" instructions="<<result["instructionsExecuted"].toInt()<<" effect="<<result["initialExecution"].toBool()
        <<" stop="<<result["stopReason"].toString()<<'\n';
    return 0;
}
