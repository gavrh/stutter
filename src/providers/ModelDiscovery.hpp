#pragma once

#include <config/ProviderPresets.hpp>
#include <domain/Model.hpp>

#include <QHash>
#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QUrl>
#include <QVector>

class QNetworkReply;

class ModelDiscovery final : public QObject {
    Q_OBJECT

public:
    explicit ModelDiscovery(QObject* parent = nullptr);

    void discover(
        const QString& providerId,
        const QString& apiStyle,
        const QUrl& endpoint,
        const QString& apiKey
    );

signals:
    void finished(
        const QString& providerId,
        const QString& endpoint,
        const QVector<stutter::Model>& models
    );
    void failed(const QString& providerId, const QString& endpoint, const QString& error);

private:
    struct PendingRequest {
        QString providerId;
        QString endpoint;
        stutter::ApiStyle apiStyle = stutter::ApiStyle::OpenAI;
        QString apiKey;
        QUrl url;
        QUrl fallbackUrl;
        bool usedFallback = false;
    };

    void startRequest(const PendingRequest& request);
    void finishRequest(QNetworkReply* reply);

    QNetworkAccessManager network_;
    QHash<QNetworkReply*, PendingRequest> requests_;
};
