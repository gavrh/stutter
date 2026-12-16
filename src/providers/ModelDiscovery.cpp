#include <providers/ModelDiscovery.hpp>

#include <providers/EndpointUtils.hpp>

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>

#include <initializer_list>

static qint64 positiveInteger(const QJsonValue& value) {
    if (value.isDouble()) {
        const double number = value.toDouble();
        if (number > 0.0) return static_cast<qint64>(number);
        return 0;
    }
    if (value.isString()) {
        bool ok = false;
        const qint64 number = value.toString().toLongLong(&ok);
        if (ok && number > 0) return number;
    }
    return 0;
}

static qint64 firstPositive(std::initializer_list<QJsonValue> values) {
    for (const QJsonValue& value : values) {
        const qint64 number = positiveInteger(value);
        if (number > 0) return number;
    }
    return 0;
}

static double priceValue(const QJsonValue& value) {
    if (value.isDouble()) return value.toDouble();
    if (value.isString()) {
        bool ok = false;
        const double number = value.toString().toDouble(&ok);
        if (ok) return number;
    }
    return -1.0;
}

static QString responseErrorMessage(const QByteArray& body, const QString& fallback) {
    const QJsonDocument document = QJsonDocument::fromJson(body);
    if (!document.isObject()) return fallback;
    const QJsonValue error = document.object().value(QStringLiteral("error"));
    if (error.isObject()) {
        const QString message = error.toObject().value(QStringLiteral("message")).toString();
        if (!message.isEmpty()) return message;
    }
    if (error.isString() && !error.toString().isEmpty()) return error.toString();
    const QString message = document.object().value(QStringLiteral("message")).toString();
    return message.isEmpty() ? fallback : message;
}

static stutter::Model parseModel(
    const QJsonObject& object,
    const QString& providerId,
    stutter::ApiStyle style
) {
    stutter::Model model;
    model.providerId = providerId;
    model.id = object.value(QStringLiteral("id")).toString();
    if (model.id.isEmpty()) {
        model.id = object.value(QStringLiteral("name")).toString();
    }
    if (model.id.isEmpty()) return {};

    model.name = object.value(QStringLiteral("display_name")).toString();
    if (model.name.isEmpty()) {
        model.name = object.value(QStringLiteral("name")).toString();
    }
    if (model.name.isEmpty()) {
        model.name = model.id;
    }

    const QJsonObject topProvider = object.value(QStringLiteral("top_provider")).toObject();
    model.contextWindow = firstPositive({
        topProvider.value(QStringLiteral("context_length")),
        object.value(QStringLiteral("context_length")),
        object.value(QStringLiteral("context_window")),
        object.value(QStringLiteral("max_context_length")),
        object.value(QStringLiteral("max_input_tokens")),
        object.value(QStringLiteral("input_token_limit"))
    });
    model.maxOutputTokens = firstPositive({
        topProvider.value(QStringLiteral("max_completion_tokens")),
        object.value(QStringLiteral("max_output_tokens")),
        object.value(QStringLiteral("max_completion_tokens")),
        object.value(QStringLiteral("max_tokens"))
    });

    const QJsonObject pricing = object.value(QStringLiteral("pricing")).toObject();
    if (!pricing.isEmpty()) {
        const double prompt = priceValue(pricing.value(QStringLiteral("prompt")));
        const double completion = priceValue(pricing.value(QStringLiteral("completion")));
        if (prompt >= 0.0) model.inputPricePerMillion = prompt * 1000000.0;
        if (completion >= 0.0) model.outputPricePerMillion = completion * 1000000.0;
    }

    model.capabilities = stutter::ModelCapability::Text;
    model.capabilities |= stutter::ModelCapability::Streaming;
    model.capabilities |= stutter::ModelCapability::Tools;

    bool supportedParametersKnown = false;
    bool supportsReasoning = false;
    const QJsonValue supportedParametersValue = object.value(QStringLiteral("supported_parameters"));
    if (supportedParametersValue.isArray()) {
        supportedParametersKnown = true;
        for (const QJsonValue& parameter : supportedParametersValue.toArray()) {
            const QString name = parameter.toString();
            if (name == QStringLiteral("reasoning")
                || name == QStringLiteral("include_reasoning")
                || name == QStringLiteral("reasoning_effort")) {
                supportsReasoning = true;
            }
        }
    }
    if (supportsReasoning) {
        model.capabilities |= stutter::ModelCapability::Reasoning;
    }

    const QJsonObject architecture = object.value(QStringLiteral("architecture")).toObject();
    const QString modality = architecture.value(QStringLiteral("modality")).toString();
    const QJsonArray inputModalities = architecture.value(QStringLiteral("input_modalities")).toArray();
    bool supportsVision = modality.contains(QStringLiteral("image"), Qt::CaseInsensitive);
    for (const QJsonValue& inputModality : inputModalities) {
        if (inputModality.toString().contains(QStringLiteral("image"), Qt::CaseInsensitive)) {
            supportsVision = true;
        }
    }
    if (supportsVision) {
        model.capabilities |= stutter::ModelCapability::Vision;
    }

    if (style == stutter::ApiStyle::Anthropic) {
        model.supportedEfforts = stutter::defaultSupportedEfforts();
    } else if (!supportedParametersKnown || supportsReasoning) {
        model.supportedEfforts = stutter::defaultSupportedEfforts();
    }

    return model;
}

static QVector<stutter::Model> parseModels(
    const QByteArray& body,
    const QString& providerId,
    stutter::ApiStyle style,
    QString& error
) {
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(body, &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        error = QStringLiteral("Invalid model list response: %1").arg(parseError.errorString());
        return {};
    }
    if (!document.isObject()) {
        error = QStringLiteral("Model list response must be a JSON object");
        return {};
    }

    const QJsonObject root = document.object();
    const QJsonValue errorValue = root.value(QStringLiteral("error"));
    if (errorValue.isObject()) {
        const QString message = errorValue.toObject().value(QStringLiteral("message")).toString();
        error = message.isEmpty() ? QStringLiteral("Endpoint returned an error") : message;
        return {};
    }

    QJsonArray entries = root.value(QStringLiteral("data")).toArray();
    if (entries.isEmpty()) {
        entries = root.value(QStringLiteral("models")).toArray();
    }

    QVector<stutter::Model> models;
    for (const QJsonValue& entry : entries) {
        const QJsonObject object = entry.toObject();
        const stutter::Model model = parseModel(object, providerId, style);
        if (!model.id.isEmpty()) {
            models.append(model);
        }
    }
    if (models.isEmpty()) {
        error = QStringLiteral("Endpoint returned no models");
    }
    return models;
}

ModelDiscovery::ModelDiscovery(QObject* parent) : QObject(parent), network_(this) {}

void ModelDiscovery::discover(
    const QString& providerId,
    const QString& apiStyle,
    const QUrl& endpoint,
    const QString& apiKey
) {
    const stutter::ApiStyle style = stutter::apiStyleFromId(apiStyle);
    if (style == stutter::ApiStyle::Codex) {
        QTimer::singleShot(0, this, [this, providerId, endpoint] {
            emit failed(
                providerId,
                endpoint.toString(),
                QStringLiteral("Codex models are provided locally")
            );
        });
        return;
    }

    PendingRequest request;
    request.providerId = providerId;
    request.endpoint = endpoint.toString();
    request.apiStyle = style;
    request.apiKey = apiKey;
    if (style == stutter::ApiStyle::Anthropic) {
        request.url = stutter::anthropicModelsUrl(endpoint);
    } else {
        request.url = stutter::openAICompatibleModelsUrl(endpoint);
        request.fallbackUrl = stutter::openAICompatibleAlternateModelsUrl(endpoint);
    }
    startRequest(request);
}

void ModelDiscovery::startRequest(const PendingRequest& request) {
    QNetworkRequest networkRequest(request.url);
    networkRequest.setTransferTimeout(30000);
    networkRequest.setRawHeader("Accept", "application/json");
    if (request.apiStyle == stutter::ApiStyle::Anthropic) {
        if (!request.apiKey.isEmpty()) {
            networkRequest.setRawHeader("x-api-key", request.apiKey.toUtf8());
        }
        networkRequest.setRawHeader("anthropic-version", "2023-06-01");
    } else if (!request.apiKey.isEmpty()) {
        networkRequest.setRawHeader("Authorization", QByteArray("Bearer ") + request.apiKey.toUtf8());
    }

    QNetworkReply* reply = network_.get(networkRequest);
    requests_.insert(reply, request);
    connect(reply, &QNetworkReply::finished, this, [this, reply] { finishRequest(reply); });
}

void ModelDiscovery::finishRequest(QNetworkReply* reply) {
    const auto iterator = requests_.find(reply);
    if (iterator == requests_.end()) {
        reply->deleteLater();
        return;
    }
    const PendingRequest request = iterator.value();
    requests_.erase(iterator);

    const QByteArray body = reply->readAll();
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QNetworkReply::NetworkError networkError = reply->error();
    const QString networkErrorString = reply->errorString();
    reply->deleteLater();

    if (status == 404 && !request.usedFallback
        && request.fallbackUrl.isValid() && request.fallbackUrl != request.url) {
        PendingRequest retry = request;
        retry.url = request.fallbackUrl;
        retry.usedFallback = true;
        startRequest(retry);
        return;
    }

    if (networkError != QNetworkReply::NoError || status >= 400) {
        const QString fallback = status > 0
            ? QStringLiteral("HTTP %1").arg(status)
            : networkErrorString;
        emit failed(
            request.providerId,
            request.endpoint,
            responseErrorMessage(body, networkErrorString.isEmpty() ? fallback : networkErrorString)
        );
        return;
    }

    QString error;
    const QVector<stutter::Model> models = parseModels(
        body,
        request.providerId,
        request.apiStyle,
        error
    );
    if (!error.isEmpty()) {
        emit failed(request.providerId, request.endpoint, error);
        return;
    }
    emit finished(request.providerId, request.endpoint, models);
}
