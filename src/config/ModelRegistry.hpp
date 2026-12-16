#pragma once

#include <domain/Model.hpp>

#include <QHash>
#include <QString>
#include <QUrl>
#include <QVector>

class ModelRegistry {
public:
    ModelRegistry() = default;

    stutter::Model model(
        const QString& providerId,
        const QUrl& endpoint,
        const QString& modelId
    ) const;
    QVector<stutter::Model> discoveredModels(
        const QString& providerId,
        const QUrl& endpoint
    ) const;
    void setDiscoveredModels(
        const QString& providerId,
        const QUrl& endpoint,
        const QVector<stutter::Model>& models
    );

    static stutter::Model defaultModel(const QString& providerId, const QString& modelId);
    static stutter::Model withDefaults(stutter::Model model);

private:
    static QString cacheKey(const QString& providerId, const QUrl& endpoint);

    QHash<QString, QVector<stutter::Model>> models_;
};
