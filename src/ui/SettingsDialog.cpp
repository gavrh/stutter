#include <ui/SettingsDialog.hpp>

#include <config/ModelRegistry.hpp>
#include <config/ProviderPresets.hpp>
#include <providers/CodexProvider.hpp>
#include <providers/ModelDiscovery.hpp>
#include <storage/SettingsRepository.hpp>

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

static QString effortName(const QString& effort) {
    if (effort == QStringLiteral("none")) return SettingsDialog::tr("None");
    if (effort == QStringLiteral("low")) return SettingsDialog::tr("Low");
    if (effort == QStringLiteral("medium")) return SettingsDialog::tr("Medium");
    if (effort == QStringLiteral("high")) return SettingsDialog::tr("High");
    if (effort == QStringLiteral("xhigh")) return SettingsDialog::tr("Extra High");
    if (effort == QStringLiteral("max")) return SettingsDialog::tr("Maximum");
    if (effort == QStringLiteral("ultra")) return SettingsDialog::tr("Ultra");
    return effort;
}

static QString nearestLowerEffort(const QString& effort, const QStringList& supported) {
    const QStringList order {
        QStringLiteral("none"),
        QStringLiteral("low"),
        QStringLiteral("medium"),
        QStringLiteral("high"),
        QStringLiteral("xhigh"),
        QStringLiteral("max"),
        QStringLiteral("ultra")
    };
    for (int index = order.indexOf(effort) - 1; index >= 0; --index) {
        if (supported.contains(order.at(index))) return order.at(index);
    }
    return supported.isEmpty() ? QString() : supported.first();
}

static QString modelTooltip(const stutter::Model& model) {
    QStringList lines;
    if (!model.name.isEmpty() && model.name != model.id) {
        lines.append(model.name);
    }
    if (model.contextWindow > 0) {
        lines.append(
            SettingsDialog::tr("Context: %1 tokens").arg(model.contextWindow)
        );
    }
    if (model.maxOutputTokens > 0) {
        lines.append(
            SettingsDialog::tr("Max output: %1 tokens").arg(model.maxOutputTokens)
        );
    }
    if (model.inputPricePerMillion >= 0.0 || model.outputPricePerMillion >= 0.0) {
        const QString input = model.inputPricePerMillion >= 0.0
            ? QString::number(model.inputPricePerMillion, 'f', 2)
            : QStringLiteral("?");
        const QString output = model.outputPricePerMillion >= 0.0
            ? QString::number(model.outputPricePerMillion, 'f', 2)
            : QStringLiteral("?");
        lines.append(
            SettingsDialog::tr("Price per million tokens: %1 / %2").arg(input, output)
        );
    }
    return lines.join(QLatin1Char('\n'));
}

SettingsDialog::SettingsDialog(
    ModelRegistry& modelRegistry,
    CodexProvider& codexProvider,
    stutter::SettingsRepository* settings,
    QWidget* parent
) : QDialog(parent),
    modelRegistry_(modelRegistry),
    codexProvider_(codexProvider),
    settingsRepository_(settings) {
    setWindowTitle(tr("Stutter Settings"));
    setModal(false);
    resize(520, 420);

    auto* root = new QVBoxLayout(this);
    auto* providerForm = new QFormLayout;
    providerBox_ = new QComboBox(this);
    addProviderButton_ = new QPushButton(tr("Add..."), this);
    auto* providerRow = new QHBoxLayout;
    providerRow->addWidget(providerBox_, 1);
    providerRow->addWidget(addProviderButton_);

    modelBox_ = new QComboBox(this);
    modelBox_->setEditable(true);
    modelBox_->setInsertPolicy(QComboBox::NoInsert);
    if (QLineEdit* edit = modelBox_->lineEdit()) {
        edit->setPlaceholderText(tr("Model id"));
    }
    refreshModelsButton_ = new QPushButton(tr("Refresh"), this);
    auto* modelRow = new QHBoxLayout;
    modelRow->addWidget(modelBox_, 1);
    modelRow->addWidget(refreshModelsButton_);

    effortBox_ = new QComboBox(this);
    apiKeyEdit_ = new QLineEdit(this);
    apiKeyEdit_->setEchoMode(QLineEdit::Password);
    apiKeyEdit_->setPlaceholderText(tr("API key"));
    endpointEdit_ = new QLineEdit(this);
    endpointEdit_->setPlaceholderText(tr("API base URL"));
    apiKeyLabel_ = new QLabel(tr("API key"), this);
    endpointLabel_ = new QLabel(tr("Endpoint"), this);
    providerForm->addRow(tr("Provider"), providerRow);
    providerForm->addRow(tr("Model"), modelRow);
    providerForm->addRow(tr("Effort"), effortBox_);
    providerForm->addRow(apiKeyLabel_, apiKeyEdit_);
    providerForm->addRow(endpointLabel_, endpointEdit_);

    modelStatus_ = new QLabel(this);
    modelStatus_->setWordWrap(true);
    modelStatus_->setTextInteractionFlags(Qt::TextSelectableByMouse);

    codexBox_ = new QGroupBox(tr("Codex"), this);
    auto* codexLayout = new QVBoxLayout(codexBox_);
    codexStatus_ = new QLabel(codexProvider_.connectionStatus(), codexBox_);
    codexStatus_->setWordWrap(true);
    codexLayout->addWidget(codexStatus_);

    auto* permissionBox = new QGroupBox(tr("Tool permissions"), this);
    auto* permissionLayout = new QVBoxLayout(permissionBox);
    permissionLayout->addWidget(new QLabel(
        tr("Read-only inspection does not require confirmation."), permissionBox
    ));
    analysisPermission_ = new QCheckBox(tr("Allow analysis changes"), permissionBox);
    binaryPermission_ = new QCheckBox(tr("Allow binary modifications"), permissionBox);
    debuggerPermission_ = new QCheckBox(tr("Allow debugger control"), permissionBox);
    permissionLayout->addWidget(analysisPermission_);
    permissionLayout->addWidget(binaryPermission_);
    permissionLayout->addWidget(debuggerPermission_);

    auto* buttons = new QDialogButtonBox(
        QDialogButtonBox::Save | QDialogButtonBox::Cancel,
        this
    );
    connect(buttons, &QDialogButtonBox::accepted, this, [this] {
        saveSettings();
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    root->addLayout(providerForm);
    root->addWidget(modelStatus_);
    root->addWidget(codexBox_);
    root->addWidget(permissionBox);
    root->addStretch();
    root->addWidget(buttons);

    modelDiscovery_ = new ModelDiscovery(this);
    connect(modelDiscovery_, &ModelDiscovery::finished, this,
        [this](
            const QString& providerId,
            const QString& endpoint,
            const QVector<stutter::Model>& models
        ) {
            onDiscoveryFinished(providerId, endpoint, models);
        });
    connect(modelDiscovery_, &ModelDiscovery::failed, this,
        [this](const QString& providerId, const QString& endpoint, const QString& error) {
            onDiscoveryFailed(providerId, endpoint, error);
        });

    connect(providerBox_, &QComboBox::currentIndexChanged, this, [this](int) {
        if (updating_) return;
        stashCurrentDraft();
        currentProviderId_ = providerId();
        loadProviderDraft(currentProviderId_);
    });
    connect(modelBox_, &QComboBox::editTextChanged, this, [this](const QString&) {
        if (updating_) return;
        updateEfforts();
    });
    connect(modelBox_, &QComboBox::currentIndexChanged, this, [this](int) {
        if (updating_) return;
        updateEfforts();
    });
    connect(effortBox_, &QComboBox::currentIndexChanged, this, [this](int) {
        if (updating_) return;
        auto iterator = drafts_.find(providerId());
        if (iterator != drafts_.end()) {
            iterator->effort = effort();
        }
    });
    connect(effortBox_, &QComboBox::activated, this, [this](int) {
        auto iterator = drafts_.find(providerId());
        if (iterator != drafts_.end()) {
            iterator->effort = effort();
        }
    });
    connect(endpointEdit_, &QLineEdit::textChanged, this, [this](const QString& text) {
        if (updating_) return;
        auto iterator = drafts_.find(providerId());
        if (iterator != drafts_.end()) {
            iterator->endpoint = text.trimmed();
        }
        updateEfforts();
    });
    connect(addProviderButton_, &QPushButton::clicked, this, &SettingsDialog::addCustomProvider);
    connect(refreshModelsButton_, &QPushButton::clicked, this, &SettingsDialog::refreshModels);
    connect(&codexProvider_, &CodexProvider::connectionStatusChanged, this,
        [this](const QString& text, bool, bool) {
            codexStatus_->setText(text);
        });

    loadSettings();
}

QString SettingsDialog::providerId() const {
    const QString id = providerBox_->currentData().toString();
    return id.isEmpty() ? currentProviderId_ : id;
}

void SettingsDialog::setProviderId(const QString& providerId) {
    const int index = providerBox_->findData(providerId);
    if (index >= 0 && index != providerBox_->currentIndex()) {
        providerBox_->setCurrentIndex(index);
    }
}

QString SettingsDialog::model() const { return modelBox_->currentText().trimmed(); }

void SettingsDialog::setModel(const QString& model) {
    if (updating_) {
        modelBox_->setEditText(model);
        return;
    }
    modelBox_->setEditText(model);
    auto iterator = drafts_.find(providerId());
    if (iterator != drafts_.end()) {
        iterator->model = model;
    }
    updateEfforts();
}

QString SettingsDialog::effort() const { return effortBox_->currentData().toString(); }

void SettingsDialog::setEffort(const QString& effort) {
    auto iterator = drafts_.find(providerId());
    if (iterator != drafts_.end()) {
        iterator->effort = effort;
    }
    updateEfforts();
}

QString SettingsDialog::apiStyle() const {
    const auto iterator = drafts_.find(providerId());
    if (iterator != drafts_.end() && !iterator->apiStyle.isEmpty()) {
        return iterator->apiStyle;
    }
    const stutter::ProviderPreset* preset = stutter::findProviderPreset(providerId());
    return preset ? stutter::apiStyleId(preset->apiStyle) : QStringLiteral("openai");
}

QString SettingsDialog::apiKey() const { return apiKeyEdit_->text(); }

void SettingsDialog::setApiKey(const QString& apiKey) {
    apiKeyEdit_->setText(apiKey);
    if (!updating_) {
        auto iterator = drafts_.find(providerId());
        if (iterator != drafts_.end()) {
            iterator->apiKey = apiKey;
        }
    }
}

QString SettingsDialog::endpoint() const { return endpointEdit_->text().trimmed(); }

void SettingsDialog::setEndpoint(const QString& endpoint) {
    endpointEdit_->setText(endpoint);
    if (!updating_) {
        auto iterator = drafts_.find(providerId());
        if (iterator != drafts_.end()) {
            iterator->endpoint = endpoint;
        }
        updateEfforts();
    }
}

bool SettingsDialog::allowAnalysisChanges() const { return analysisPermission_->isChecked(); }
bool SettingsDialog::allowBinaryChanges() const { return binaryPermission_->isChecked(); }
bool SettingsDialog::allowDebuggerControl() const { return debuggerPermission_->isChecked(); }

QUrl SettingsDialog::effectiveEndpoint(const QString& providerId) const {
    const ProviderDraft draft = drafts_.value(providerId);
    const QString endpoint = draft.endpoint.trimmed();
    if (!endpoint.isEmpty()) {
        return QUrl(endpoint);
    }
    return stutter::defaultEndpointForProvider(providerId);
}

void SettingsDialog::populateModels(const QString& desiredModel) {
    const bool wasUpdating = updating_;
    updating_ = true;
    const QString provider = providerId();
    const QUrl endpoint = effectiveEndpoint(provider);
    modelBox_->clear();

    QHash<QString, bool> seen;
    auto addModel = [this, &seen](const stutter::Model& model) {
        if (model.id.isEmpty() || seen.contains(model.id)) return;
        seen.insert(model.id, true);
        modelBox_->addItem(model.id, model.id);
        const int index = modelBox_->count() - 1;
        modelBox_->setItemData(index, modelTooltip(model), Qt::ToolTipRole);
    };

    for (const stutter::Model& candidate : modelRegistry_.discoveredModels(provider, endpoint)) {
        addModel(candidate);
    }
    const int matchingIndex = modelBox_->findText(desiredModel);
    if (matchingIndex >= 0) {
        modelBox_->setCurrentIndex(matchingIndex);
    } else {
        modelBox_->setEditText(desiredModel);
    }
    updating_ = wasUpdating;
    updateEfforts();
}

void SettingsDialog::updateEfforts() {
    const bool wasUpdating = updating_;
    updating_ = true;
    effortBox_->clear();

    const QString provider = providerId();
    const stutter::Model selectedModel = modelRegistry_.model(
        provider,
        effectiveEndpoint(provider),
        model()
    );
    auto draftIterator = drafts_.find(provider);
    if (selectedModel.supportedEfforts.isEmpty()) {
        effortBox_->addItem(tr("Default"), QString());
        effortBox_->setEnabled(false);
        effortBox_->setCurrentIndex(0);
        if (draftIterator != drafts_.end()) {
            draftIterator->effort.clear();
        }
        updating_ = wasUpdating;
        return;
    }

    if (selectedModel.defaultEffort.isEmpty()) {
        effortBox_->addItem(tr("Default"), QString());
    }
    for (const QString& supportedEffort : selectedModel.supportedEfforts) {
        effortBox_->addItem(effortName(supportedEffort), supportedEffort);
    }

    QString desired = draftIterator != drafts_.end() ? draftIterator->effort : QString();
    if (desired.isEmpty()) {
        desired = selectedModel.defaultEffort;
    }
    if (!desired.isEmpty() && !selectedModel.supportedEfforts.contains(desired)) {
        desired = nearestLowerEffort(desired, selectedModel.supportedEfforts);
    }
    int index = effortBox_->findData(desired);
    if (index < 0) {
        index = 0;
    }
    effortBox_->setCurrentIndex(index);
    effortBox_->setEnabled(true);
    if (draftIterator != drafts_.end()) {
        draftIterator->effort = effortBox_->currentData().toString();
    }
    updating_ = wasUpdating;
}

void SettingsDialog::updateProviderUi() {
    const bool codexSelected = providerId() == QStringLiteral("codex");
    codexBox_->setVisible(codexSelected);
    apiKeyLabel_->setVisible(!codexSelected);
    apiKeyEdit_->setVisible(!codexSelected);
    endpointLabel_->setVisible(!codexSelected);
    endpointEdit_->setVisible(!codexSelected);
    refreshModelsButton_->setEnabled(!codexSelected && pendingDiscoveries_ == 0);
    if (codexSelected) {
        modelStatus_->setText(tr("Codex uses a fixed model list."));
    }
    if (codexSelected && !codexProvider_.isConnected()) {
        codexProvider_.connectChatGpt();
    } else if (!codexSelected) {
        codexProvider_.disconnect();
    }
}

void SettingsDialog::loadProviderDraft(const QString& providerId) {
    const ProviderDraft draft = drafts_.value(providerId);
    const bool wasUpdating = updating_;
    updating_ = true;
    if (!draft.endpoint.isEmpty()) {
        endpointEdit_->setText(draft.endpoint);
    } else {
        endpointEdit_->setText(stutter::defaultEndpointForProvider(providerId).toString());
    }
    apiKeyEdit_->setText(draft.apiKey);
    modelStatus_->clear();
    updating_ = wasUpdating;
    populateModels(draft.model);
    updateProviderUi();
}

void SettingsDialog::stashCurrentDraft() {
    if (currentProviderId_.isEmpty()) return;
    auto iterator = drafts_.find(currentProviderId_);
    if (iterator == drafts_.end()) return;
    iterator->endpoint = endpoint();
    iterator->apiKey = apiKey();
    iterator->model = model();
    iterator->effort = effort();
}

void SettingsDialog::addCustomProvider() {
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Add provider"));
    auto* form = new QFormLayout(&dialog);
    auto* nameEdit = new QLineEdit(&dialog);
    nameEdit->setPlaceholderText(tr("Local endpoint"));
    auto* styleBox = new QComboBox(&dialog);
    styleBox->addItem(tr("OpenAI-compatible"), QStringLiteral("openai"));
    styleBox->addItem(tr("Anthropic-compatible"), QStringLiteral("anthropic"));
    form->addRow(tr("Name"), nameEdit);
    form->addRow(tr("API style"), styleBox);
    auto* buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
        &dialog
    );
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    form->addRow(buttons);
    if (dialog.exec() != QDialog::Accepted) return;

    QString name = nameEdit->text().trimmed();
    if (name.isEmpty()) {
        name = tr("Custom provider");
    }

    int suffix = 1;
    QString id;
    do {
        id = QStringLiteral("custom-%1").arg(suffix++);
    } while (drafts_.contains(id));

    stashCurrentDraft();
    ProviderDraft draft;
    draft.id = id;
    draft.name = name;
    draft.apiStyle = styleBox->currentData().toString();
    drafts_.insert(id, draft);
    providerOrder_.append(id);

    updating_ = true;
    providerBox_->addItem(name, id);
    providerBox_->setCurrentIndex(providerBox_->findData(id));
    updating_ = false;
    currentProviderId_ = id;
    loadProviderDraft(id);
}

void SettingsDialog::refreshModels() {
    if (providerId() == QStringLiteral("codex")) {
        modelStatus_->setText(tr("Codex uses a fixed model list."));
        return;
    }
    stashCurrentDraft();
    const QString provider = providerId();
    const QUrl endpoint = effectiveEndpoint(provider);
    if (endpoint.isEmpty()) {
        modelStatus_->setText(tr("Enter an endpoint before loading models."));
        return;
    }
    modelStatus_->setText(tr("Loading models..."));
    refreshModelsButton_->setEnabled(false);
    ++pendingDiscoveries_;
    modelDiscovery_->discover(provider, apiStyle(), endpoint, apiKey());
}

void SettingsDialog::onDiscoveryFinished(
    const QString& providerId,
    const QString& endpoint,
    const QVector<stutter::Model>& models
) {
    modelRegistry_.setDiscoveredModels(providerId, QUrl(endpoint), models);
    pendingDiscoveries_ = qMax(0, pendingDiscoveries_ - 1);
    const bool current = providerId == this->providerId();
    if (current) {
        populateModels(model());
        modelStatus_->setText(tr("Loaded %1 models").arg(models.size()));
    }
    if (this->providerId() != QStringLiteral("codex")) {
        refreshModelsButton_->setEnabled(pendingDiscoveries_ == 0);
    }
}

void SettingsDialog::onDiscoveryFailed(
    const QString& providerId,
    const QString&,
    const QString& error
) {
    pendingDiscoveries_ = qMax(0, pendingDiscoveries_ - 1);
    if (providerId == this->providerId()) {
        modelStatus_->setText(tr("Model discovery failed: %1").arg(error));
    }
    if (this->providerId() != QStringLiteral("codex")) {
        refreshModelsButton_->setEnabled(pendingDiscoveries_ == 0);
    }
}

void SettingsDialog::loadSettings() {
    updating_ = true;
    drafts_.clear();
    providerOrder_.clear();
    providerBox_->clear();

    const QString savedProvider = settingsRepository_
        ? settingsRepository_->value(QStringLiteral("provider"), QStringLiteral("openai"))
        : QStringLiteral("openai");
    const QString globalModel = settingsRepository_
        ? settingsRepository_->value(QStringLiteral("model"))
        : QString();
    const QString globalEffort = settingsRepository_
        ? settingsRepository_->value(QStringLiteral("effort"))
        : QString();

    for (const stutter::ProviderPreset& preset : stutter::builtInProviderPresets()) {
        ProviderDraft draft;
        draft.id = preset.id;
        draft.name = preset.name;
        draft.apiStyle = stutter::apiStyleId(preset.apiStyle);
        draft.endpoint = settingsRepository_
            ? settingsRepository_->value(
                QStringLiteral("endpoint.") + preset.id,
                preset.defaultEndpoint.toString()
            )
            : preset.defaultEndpoint.toString();
        draft.apiKey = settingsRepository_ ? settingsRepository_->apiKey(preset.id) : QString();
        draft.model = settingsRepository_
            ? settingsRepository_->value(QStringLiteral("model.") + preset.id)
            : QString();
        if (draft.model.isEmpty() && preset.id == savedProvider) {
            draft.model = globalModel;
        }
        draft.effort = settingsRepository_
            ? settingsRepository_->value(QStringLiteral("effort.") + preset.id)
            : QString();
        if (draft.effort.isEmpty() && preset.id == savedProvider) {
            draft.effort = globalEffort;
        }
        drafts_.insert(draft.id, draft);
        providerOrder_.append(draft.id);
        providerBox_->addItem(draft.name, draft.id);
    }

    if (settingsRepository_) {
        const QString customJson = settingsRepository_->value(QStringLiteral("customProviders"));
        if (!customJson.isEmpty()) {
            const QJsonDocument document = QJsonDocument::fromJson(customJson.toUtf8());
            for (const QJsonValue& value : document.array()) {
                const QJsonObject object = value.toObject();
                const QString id = object.value(QStringLiteral("id")).toString();
                if (id.isEmpty() || drafts_.contains(id)) continue;
                ProviderDraft draft;
                draft.id = id;
                draft.name = object.value(QStringLiteral("name")).toString(id);
                draft.apiStyle = stutter::apiStyleId(
                    stutter::apiStyleFromId(
                        object.value(QStringLiteral("apiStyle")).toString()
                    )
                );
                draft.endpoint = settingsRepository_->value(QStringLiteral("endpoint.") + id);
                draft.apiKey = settingsRepository_->apiKey(id);
                draft.model = settingsRepository_->value(QStringLiteral("model.") + id);
                if (draft.model.isEmpty() && id == savedProvider) {
                    draft.model = globalModel;
                }
                draft.effort = settingsRepository_->value(QStringLiteral("effort.") + id);
                if (draft.effort.isEmpty() && id == savedProvider) {
                    draft.effort = globalEffort;
                }
                drafts_.insert(draft.id, draft);
                providerOrder_.append(draft.id);
                providerBox_->addItem(draft.name, draft.id);
            }
        }

        if (!savedProvider.isEmpty() && !drafts_.contains(savedProvider)) {
            ProviderDraft draft;
            draft.id = savedProvider;
            draft.name = savedProvider;
            draft.apiStyle = QStringLiteral("openai");
            draft.endpoint = settingsRepository_->value(QStringLiteral("endpoint.") + savedProvider);
            draft.apiKey = settingsRepository_->apiKey(savedProvider);
            draft.model = settingsRepository_->value(
                QStringLiteral("model.") + savedProvider,
                globalModel
            );
            draft.effort = settingsRepository_->value(
                QStringLiteral("effort.") + savedProvider,
                globalEffort
            );
            drafts_.insert(draft.id, draft);
            providerOrder_.append(draft.id);
            providerBox_->addItem(draft.name, draft.id);
        }
    }

    const int providerIndex = providerBox_->findData(savedProvider);
    if (providerIndex >= 0) {
        providerBox_->setCurrentIndex(providerIndex);
    } else {
        providerBox_->setCurrentIndex(0);
    }
    currentProviderId_ = providerId();
    updating_ = false;
    loadProviderDraft(currentProviderId_);

    if (settingsRepository_) {
        analysisPermission_->setChecked(
            settingsRepository_->value(QStringLiteral("permission.analysis")) == QStringLiteral("1")
        );
        binaryPermission_->setChecked(
            settingsRepository_->value(QStringLiteral("permission.binary")) == QStringLiteral("1")
        );
        debuggerPermission_->setChecked(
            settingsRepository_->value(QStringLiteral("permission.debugger")) == QStringLiteral("1")
        );
    }
}

void SettingsDialog::saveSettings() {
    if (!settingsRepository_) return;
    stashCurrentDraft();

    QJsonArray customProviders;
    for (const QString& id : providerOrder_) {
        const auto iterator = drafts_.find(id);
        if (iterator == drafts_.end()) continue;
        const ProviderDraft& draft = iterator.value();
        if (!stutter::findProviderPreset(id)) {
            customProviders.append(QJsonObject {
                {QStringLiteral("id"), draft.id},
                {QStringLiteral("name"), draft.name},
                {QStringLiteral("apiStyle"), draft.apiStyle}
            });
        }
        settingsRepository_->setValue(QStringLiteral("endpoint.") + id, draft.endpoint);
        settingsRepository_->setValue(QStringLiteral("model.") + id, draft.model);
        settingsRepository_->setValue(QStringLiteral("effort.") + id, draft.effort);
        settingsRepository_->setApiKey(id, draft.apiKey);
    }
    if (customProviders.isEmpty()) {
        settingsRepository_->remove(QStringLiteral("customProviders"));
    } else {
        settingsRepository_->setValue(
            QStringLiteral("customProviders"),
            QString::fromUtf8(QJsonDocument(customProviders).toJson(QJsonDocument::Compact))
        );
    }

    const QString activeProvider = providerId();
    const ProviderDraft activeDraft = drafts_.value(activeProvider);
    settingsRepository_->setValue(QStringLiteral("provider"), activeProvider);
    settingsRepository_->setValue(QStringLiteral("model"), activeDraft.model);
    settingsRepository_->setValue(QStringLiteral("effort"), activeDraft.effort);
    settingsRepository_->setValue(
        QStringLiteral("permission.analysis"),
        analysisPermission_->isChecked() ? QStringLiteral("1") : QStringLiteral("0")
    );
    settingsRepository_->setValue(
        QStringLiteral("permission.binary"),
        binaryPermission_->isChecked() ? QStringLiteral("1") : QStringLiteral("0")
    );
    settingsRepository_->setValue(
        QStringLiteral("permission.debugger"),
        debuggerPermission_->isChecked() ? QStringLiteral("1") : QStringLiteral("0")
    );
}
