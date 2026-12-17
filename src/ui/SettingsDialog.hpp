#pragma once

#include <domain/Model.hpp>

#include <QDialog>
#include <QHash>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVector>

namespace stutter {
class SettingsRepository;
}

class ModelDiscovery;
class ModelRegistry;
class CodexProvider;
class QCheckBox;
class QComboBox;
class QLineEdit;
class QLabel;
class QGroupBox;
class QPushButton;

class SettingsDialog final : public QDialog {
    Q_OBJECT

public:
    explicit SettingsDialog(
        ModelRegistry& modelRegistry,
        CodexProvider& codexProvider,
        stutter::SettingsRepository* settings = nullptr,
        QWidget* parent = nullptr
    );

    QString providerId() const;
    void setProviderId(const QString& providerId);
    QString model() const;
    void setModel(const QString& model);
    QString effort() const;
    QString preferredEffort() const { return effort(); }
    void setEffort(const QString& effort);
    QString apiStyle() const;
    QString apiKey() const;
    void setApiKey(const QString& apiKey);
    QString endpoint() const;
    void setEndpoint(const QString& endpoint);

    bool allowAnalysisChanges() const;
    bool allowBinaryChanges() const;
    bool allowDebuggerControl() const;

private:
    struct ProviderDraft {
        QString id;
        QString name;
        QString apiStyle = QStringLiteral("openai");
        QString endpoint;
        QString apiKey;
        QString model;
        QString effort;
    };

    void loadSettings();
    void saveSettings();
    void stashCurrentDraft();
    void loadProviderDraft(const QString& providerId);
    void addCustomProvider();
    void refreshModels();
    void onDiscoveryFinished(
        const QString& providerId,
        const QString& endpoint,
        const QVector<stutter::Model>& models
    );
    void onDiscoveryFailed(const QString& providerId, const QString& endpoint, const QString& error);
    void populateModels(const QString& desiredModel);
    void updateEfforts();
    void updateProviderUi();
    QUrl effectiveEndpoint(const QString& providerId) const;

    ModelRegistry& modelRegistry_;
    ModelDiscovery* modelDiscovery_ = nullptr;
    CodexProvider& codexProvider_;
    stutter::SettingsRepository* settingsRepository_;
    QComboBox* providerBox_;
    QComboBox* modelBox_;
    QComboBox* effortBox_;
    QLineEdit* apiKeyEdit_;
    QLineEdit* endpointEdit_;
    QLabel* apiKeyLabel_;
    QLabel* endpointLabel_;
    QLabel* modelStatus_;
    QPushButton* addProviderButton_;
    QPushButton* refreshModelsButton_;
    QGroupBox* codexBox_;
    QLabel* codexStatus_;
    QCheckBox* analysisPermission_;
    QCheckBox* binaryPermission_;
    QCheckBox* debuggerPermission_;
    QHash<QString, ProviderDraft> drafts_;
    QStringList providerOrder_;
    QString currentProviderId_;
    int pendingDiscoveries_ = 0;
    bool updating_ = false;
};
