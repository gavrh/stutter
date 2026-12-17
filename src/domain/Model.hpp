#pragma once

#include <QFlags>
#include <QString>
#include <QStringList>
#include <QtGlobal>

namespace stutter {

constexpr qint64 maxRequestedOutputTokens = 16384;
constexpr qint64 defaultContextWindow = 128000;
constexpr qint64 defaultMaxOutputTokens = 4096;

inline QStringList defaultSupportedEfforts() {
    return {
        QStringLiteral("none"),
        QStringLiteral("low"),
        QStringLiteral("medium"),
        QStringLiteral("high"),
        QStringLiteral("xhigh"),
        QStringLiteral("max"),
        QStringLiteral("ultra")
    };
}

enum class ModelCapability : quint32 {
    None = 0,
    Text = 1 << 0,
    Vision = 1 << 1,
    Reasoning = 1 << 2,
    Streaming = 1 << 3,
    Tools = 1 << 4
};
Q_DECLARE_FLAGS(ModelCapabilities, ModelCapability)

struct Model {
    QString providerId;
    QString id;
    QString name;
    qint64 contextWindow = 0;
    qint64 maxOutputTokens = 0;
    ModelCapabilities capabilities;
    QStringList supportedEfforts;
    QString defaultEffort;
    double inputPricePerMillion = -1.0;
    double outputPricePerMillion = -1.0;

    bool supports(ModelCapability capability) const {
        return capabilities.testFlag(capability);
    }
};

}

Q_DECLARE_OPERATORS_FOR_FLAGS(stutter::ModelCapabilities)
