#pragma once

#include <QString>
#include <QUrl>

namespace stutter {

QUrl openAIChatCompletionsUrl(const QUrl& baseUrl);
QUrl anthropicMessagesUrl(const QUrl& baseUrl);
QUrl openAICompatibleModelsUrl(const QUrl& baseUrl);
QUrl openAICompatibleAlternateModelsUrl(const QUrl& baseUrl);
QUrl anthropicModelsUrl(const QUrl& baseUrl);
QString endpointKey(const QUrl& endpoint);

}
