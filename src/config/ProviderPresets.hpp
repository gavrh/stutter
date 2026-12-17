#pragma once

#include <QString>
#include <QUrl>
#include <QVector>

namespace stutter {

enum class ApiStyle {
    OpenAI,
    Anthropic,
    Codex
};

struct ProviderPreset {
    QString id;
    QString name;
    QUrl defaultEndpoint;
    ApiStyle apiStyle = ApiStyle::OpenAI;
};

const QVector<ProviderPreset>& builtInProviderPresets();
const ProviderPreset* findProviderPreset(const QString& providerId);
QString apiStyleId(ApiStyle style);
ApiStyle apiStyleFromId(const QString& id, ApiStyle fallback = ApiStyle::OpenAI);
QUrl defaultEndpointForProvider(const QString& providerId);
QString displayNameForProvider(const QString& providerId);

}
