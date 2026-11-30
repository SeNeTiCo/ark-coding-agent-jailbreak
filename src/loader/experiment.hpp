#pragma once
#include <QJsonObject>
#include <QString>

struct ExperimentLimits {
    int instructions = 100;
    int milliseconds = 1000;
    bool unicorn = true;
    QString inputCategory = "Origem não verificada";
};

// Interprets bytes in private buffers; never transfers control to guest code.
QJsonObject runExperiment(const QString& source, ExperimentLimits limits = {});
