#pragma once

#include <QJsonObject>
#include <QObject>
#include <QUrl>

class QNetworkAccessManager;

namespace zhixu {

struct ChatCompletionConfig {
    QUrl endpoint;
    QString model;
    QString apiKey;
    double temperature = 0.65;
    QJsonObject extraHeaders;
    bool customJson = false;
    QString requestTemplate;
    QString responsePath = QStringLiteral("choices.0.message.content");
};

// Async OpenAI Chat Completions-compatible client. The caller owns the config
// and should keep secrets in the platform's secure credential store in a
// desktop application (never commit keys to source control).
class ChatCompletionClient final : public QObject {
    Q_OBJECT
public:
    explicit ChatCompletionClient(QObject *parent = nullptr);

    void complete(const ChatCompletionConfig &config,
                  const QString &systemPrompt,
                  const QString &userText);

signals:
    void completed(const QString &text);
    void failed(const QString &message);

private:
    QNetworkAccessManager *m_network;
};

} // namespace zhixu
