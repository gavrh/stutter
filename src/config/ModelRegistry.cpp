#include <config/ModelRegistry.hpp>

#include <providers/EndpointUtils.hpp>

stutter::Model ModelRegistry::defaultModel(const QString& providerId, const QString& modelId) {
    stutter::Model model;
    model.providerId = providerId;
    model.id = modelId;
    model.name = modelId;
    model.contextWindow = stutter::defaultContextWindow;
    model.maxOutputTokens = stutter::defaultMaxOutputTokens;
    model.capabilities = stutter::ModelCapability::Text;
    model.capabilities |= stutter::ModelCapability::Streaming;
    model.capabilities |= stutter::ModelCapability::Tools;
    model.supportedEfforts = stutter::defaultSupportedEfforts();
    return model;
}

stutter::Model ModelRegistry::withDefaults(stutter::Model model) {
    if (model.name.isEmpty()) {
        model.name = model.id;
    }
    if (model.contextWindow <= 0) {
        model.contextWindow = stutter::defaultContextWindow;
    }
    if (model.maxOutputTokens <= 0) {
        model.maxOutputTokens = stutter::defaultMaxOutputTokens;
    }
    if (model.capabilities.toInt() == 0) {
        model.capabilities = stutter::ModelCapability::Text;
        model.capabilities |= stutter::ModelCapability::Streaming;
        model.capabilities |= stutter::ModelCapability::Tools;
    }
    return model;
}

QString ModelRegistry::cacheKey(const QString& providerId, const QUrl& endpoint) {
    return providerId + QLatin1Char('\n') + stutter::endpointKey(endpoint);
}

stutter::Model ModelRegistry::model(
    const QString& providerId,
    const QUrl& endpoint,
    const QString& modelId
) const {
    const QVector<stutter::Model> discovered = discoveredModels(providerId, endpoint);
    for (const stutter::Model& candidate : discovered) {
        if (candidate.id == modelId) {
            return withDefaults(candidate);
        }
    }

    return defaultModel(providerId, modelId);
}

QVector<stutter::Model> ModelRegistry::discoveredModels(
    const QString& providerId,
    const QUrl& endpoint
) const {
    return models_.value(cacheKey(providerId, endpoint));
}

void ModelRegistry::setDiscoveredModels(
    const QString& providerId,
    const QUrl& endpoint,
    const QVector<stutter::Model>& models
) {
    QVector<stutter::Model> normalized;
    normalized.reserve(models.size());
    for (stutter::Model model : models) {
        model.providerId = providerId;
        if (model.name.isEmpty()) {
            model.name = model.id;
        }
        normalized.append(withDefaults(model));
    }
    models_.insert(cacheKey(providerId, endpoint), normalized);
}
