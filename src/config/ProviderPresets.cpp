#include <config/ProviderPresets.hpp>

const QVector<stutter::ProviderPreset>& stutter::builtInProviderPresets() {
    static const QVector<ProviderPreset> presets = [] {
        ProviderPreset openai;
        openai.id = QStringLiteral("openai");
        openai.name = QStringLiteral("OpenAI");
        openai.defaultEndpoint = QUrl(QStringLiteral("https://api.openai.com/"));
        openai.apiStyle = ApiStyle::OpenAI;

        ProviderPreset codex;
        codex.id = QStringLiteral("codex");
        codex.name = QStringLiteral("Codex (ChatGPT)");
        codex.defaultEndpoint = QUrl();
        codex.apiStyle = ApiStyle::Codex;

        ProviderPreset anthropic;
        anthropic.id = QStringLiteral("anthropic");
        anthropic.name = QStringLiteral("Anthropic");
        anthropic.defaultEndpoint = QUrl(QStringLiteral("https://api.anthropic.com/"));
        anthropic.apiStyle = ApiStyle::Anthropic;

        ProviderPreset deepseek;
        deepseek.id = QStringLiteral("deepseek");
        deepseek.name = QStringLiteral("DeepSeek");
        deepseek.defaultEndpoint = QUrl(QStringLiteral("https://api.deepseek.com/"));
        deepseek.apiStyle = ApiStyle::OpenAI;

        ProviderPreset openrouter;
        openrouter.id = QStringLiteral("openrouter");
        openrouter.name = QStringLiteral("Free (OpenRouter)");
        openrouter.defaultEndpoint = QUrl(QStringLiteral("https://openrouter.ai/api/"));
        openrouter.apiStyle = ApiStyle::OpenAI;

        return QVector<ProviderPreset> {openai, codex, anthropic, deepseek, openrouter};
    }();
    return presets;
}

const stutter::ProviderPreset* stutter::findProviderPreset(const QString& providerId) {
    for (const ProviderPreset& preset : builtInProviderPresets()) {
        if (preset.id == providerId) {
            return &preset;
        }
    }
    return nullptr;
}

QString stutter::apiStyleId(ApiStyle style) {
    switch (style) {
    case ApiStyle::OpenAI: return QStringLiteral("openai");
    case ApiStyle::Anthropic: return QStringLiteral("anthropic");
    case ApiStyle::Codex: return QStringLiteral("codex");
    }
    return QStringLiteral("openai");
}

stutter::ApiStyle stutter::apiStyleFromId(const QString& id, ApiStyle fallback) {
    if (id == QStringLiteral("openai")) return ApiStyle::OpenAI;
    if (id == QStringLiteral("anthropic")) return ApiStyle::Anthropic;
    if (id == QStringLiteral("codex")) return ApiStyle::Codex;
    return fallback;
}

QUrl stutter::defaultEndpointForProvider(const QString& providerId) {
    const ProviderPreset* preset = findProviderPreset(providerId);
    return preset ? preset->defaultEndpoint : QUrl();
}

QString stutter::displayNameForProvider(const QString& providerId) {
    const ProviderPreset* preset = findProviderPreset(providerId);
    return preset ? preset->name : providerId;
}
