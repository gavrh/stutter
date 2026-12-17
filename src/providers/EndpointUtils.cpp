#include <providers/EndpointUtils.hpp>

static QString trimmedPath(QUrl& url) {
    QString path = url.path();
    while (path.endsWith(QLatin1Char('/'))) {
        path.chop(1);
    }
    return path;
}

static void setUrlPath(QUrl& url, const QString& path) {
    url.setPath(path);
    url.setQuery(QString());
    url.setFragment(QString());
}

static QString withoutSuffix(QString path, const QString& suffix) {
    if (path.endsWith(suffix)) {
        path.chop(suffix.size());
    }
    return path;
}

QUrl stutter::openAIChatCompletionsUrl(const QUrl& baseUrl) {
    QUrl url = baseUrl;
    if (url.isEmpty()) {
        url = QUrl(QStringLiteral("https://api.openai.com/"));
    }
    QString path = trimmedPath(url);
    if (!path.endsWith(QStringLiteral("/chat/completions"))) {
        if (!path.endsWith(QStringLiteral("/v1"))) {
            path += QStringLiteral("/v1");
        }
        path += QStringLiteral("/chat/completions");
    }
    setUrlPath(url, path);
    return url;
}

QUrl stutter::anthropicMessagesUrl(const QUrl& baseUrl) {
    QUrl url = baseUrl;
    if (url.isEmpty()) {
        url = QUrl(QStringLiteral("https://api.anthropic.com/"));
    }
    QString path = trimmedPath(url);
    if (!path.endsWith(QStringLiteral("/messages"))) {
        if (!path.endsWith(QStringLiteral("/v1"))) {
            path += QStringLiteral("/v1");
        }
        path += QStringLiteral("/messages");
    }
    setUrlPath(url, path);
    return url;
}

QUrl stutter::openAICompatibleModelsUrl(const QUrl& baseUrl) {
    QUrl url = baseUrl;
    if (url.isEmpty()) {
        url = QUrl(QStringLiteral("https://api.openai.com/"));
    }
    QString path = trimmedPath(url);
    path = withoutSuffix(path, QStringLiteral("/chat/completions"));
    if (!path.endsWith(QStringLiteral("/models"))) {
        if (!path.endsWith(QStringLiteral("/v1"))) {
            path += QStringLiteral("/v1");
        }
        path += QStringLiteral("/models");
    }
    setUrlPath(url, path);
    return url;
}

QUrl stutter::openAICompatibleAlternateModelsUrl(const QUrl& baseUrl) {
    QUrl url = baseUrl;
    if (url.isEmpty()) {
        url = QUrl(QStringLiteral("https://api.openai.com/"));
    }
    QString path = trimmedPath(url);
    path = withoutSuffix(path, QStringLiteral("/chat/completions"));
    if (path.endsWith(QStringLiteral("/models"))) {
        return {};
    }
    if (path.endsWith(QStringLiteral("/v1"))) {
        path.chop(3);
    }
    path += QStringLiteral("/models");
    setUrlPath(url, path);
    return url;
}

QUrl stutter::anthropicModelsUrl(const QUrl& baseUrl) {
    QUrl url = baseUrl;
    if (url.isEmpty()) {
        url = QUrl(QStringLiteral("https://api.anthropic.com/"));
    }
    QString path = trimmedPath(url);
    path = withoutSuffix(path, QStringLiteral("/messages"));
    if (!path.endsWith(QStringLiteral("/models"))) {
        if (!path.endsWith(QStringLiteral("/v1"))) {
            path += QStringLiteral("/v1");
        }
        path += QStringLiteral("/models");
    }
    setUrlPath(url, path);
    return url;
}

QString stutter::endpointKey(const QUrl& endpoint) {
    if (endpoint.isEmpty()) {
        return {};
    }
    QUrl url = endpoint;
    QString path = trimmedPath(url);
    if (path.isEmpty()) {
        path = QStringLiteral("/");
    }
    url.setPath(path);
    url.setFragment(QString());
    return url.toString();
}
