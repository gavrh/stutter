#include <providers/ProviderFactory.hpp>

#include <providers/AnthropicProvider.hpp>
#include <providers/OpenAIProvider.hpp>

#include <stdexcept>

std::unique_ptr<Provider> ProviderFactory::create(
    const stutter::ProviderConfig& config,
    const QString& apiKey
) {
    QString apiStyle = config.options.value(QStringLiteral("api_style")).toString();
    if (apiStyle.isEmpty()) {
        if (config.providerId == QStringLiteral("anthropic")) {
            apiStyle = QStringLiteral("anthropic");
        } else if (config.providerId == QStringLiteral("codex")) {
            apiStyle = QStringLiteral("codex");
        } else {
            apiStyle = QStringLiteral("openai");
        }
    }

    if (apiStyle == QStringLiteral("openai")) {
        const bool includeStreamUsage = config.providerId != QStringLiteral("openrouter");
        return std::make_unique<OpenAIProvider>(apiKey, config.endpoint, includeStreamUsage);
    }
    if (apiStyle == QStringLiteral("anthropic")) {
        return std::make_unique<AnthropicProvider>(
            apiKey,
            config.options.value(
                QStringLiteral("api_version"),
                QStringLiteral("2023-06-01")
            ).toString(),
            config.endpoint
        );
    }
    throw std::invalid_argument("Unknown provider type");
}
