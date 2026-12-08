#include "zhixu/chatcompletionclient.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>

namespace zhixu {
namespace {

QByteArray jsonString(const QString &value) {
    QByteArray encoded = QJsonDocument(QJsonArray{value}).toJson(QJsonDocument::Compact);
    return encoded.mid(1, encoded.size() - 2);
}

QJsonValue atPath(QJsonValue value, const QString &path) {
    const auto parts = path.split('.', Qt::SkipEmptyParts);
    for (const auto &part : parts) {
        if (value.isObject()) {
            value = value.toObject().value(part);
        } else if (value.isArray()) {
            bool ok = false;
            const int index = part.toInt(&ok);
            if (!ok || index < 0 || index >= value.toArray().size()) return {};
            value = value.toArray().at(index);
        } else {
            return {};
        }
    }
    return value;
}

} // namespace

ChatCompletionClient::ChatCompletionClient(QObject *parent)
    : QObject(parent), m_network(new QNetworkAccessManager(this)) {}

void ChatCompletionClient::complete(const ChatCompletionConfig &config,
                                    const QString &systemPrompt,
                                    const QString &userText) {
    if (!config.endpoint.isValid() || config.endpoint.scheme().isEmpty()) {
        emit failed(QStringLiteral("API endpoint must be a valid absolute URL."));
        return;
    }
    if (config.model.trimmed().isEmpty()) {
        emit failed(QStringLiteral("Model name is required."));
        return;
    }
    if (userText.trimmed().isEmpty()) {
        emit failed(QStringLiteral("Text to edit cannot be empty."));
        return;
    }

    QNetworkRequest request(config.endpoint);
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    request.setRawHeader("Accept", "application/json");
    if (!config.customJson && !config.apiKey.isEmpty())
        request.setRawHeader("Authorization", QByteArray("Bearer ") + config.apiKey.toUtf8());
    for (auto it = config.extraHeaders.begin(); it != config.extraHeaders.end(); ++it) {
        if (it.value().isString()) {
            const QString value = it.value().toString().replace(QStringLiteral("{{apiKey}}"), config.apiKey);
            request.setRawHeader(it.key().toUtf8(), value.toUtf8());
        }
    }
    QByteArray payload;
    if (config.customJson) {
        QString templated = config.requestTemplate;
        templated.replace(QStringLiteral("{{model}}"), QString::fromUtf8(jsonString(config.model)));
        templated.replace(QStringLiteral("{{system}}"), QString::fromUtf8(jsonString(systemPrompt)));
        templated.replace(QStringLiteral("{{user}}"), QString::fromUtf8(jsonString(userText)));
        templated.replace(QStringLiteral("{{temperature}}"), QString::number(qBound(0.0, config.temperature, 2.0), 'f', 2));
        QJsonParseError parseError;
        const auto customBody = QJsonDocument::fromJson(templated.toUtf8(), &parseError);
        if (parseError.error != QJsonParseError::NoError || customBody.isNull()) {
            emit failed(QStringLiteral("Custom request template is not valid JSON: %1").arg(parseError.errorString()));
            return;
        }
        payload = customBody.toJson(QJsonDocument::Compact);
    } else {
        const QJsonObject body{
            {QStringLiteral("model"), config.model},
            {QStringLiteral("temperature"), qBound(0.0, config.temperature, 2.0)},
            {QStringLiteral("messages"), QJsonArray{
                 QJsonObject{{QStringLiteral("role"), QStringLiteral("system")},
                             {QStringLiteral("content"), systemPrompt}},
                 QJsonObject{{QStringLiteral("role"), QStringLiteral("user")},
                             {QStringLiteral("content"), userText}}
             }}
        };
        payload = QJsonDocument(body).toJson(QJsonDocument::Compact);
    }

    QNetworkReply *reply = m_network->post(request, payload);
    auto *timeout = new QTimer(reply);
    timeout->setSingleShot(true);
    connect(timeout, &QTimer::timeout, reply, &QNetworkReply::abort);
    timeout->start(60000);
    connect(reply, &QNetworkReply::finished, this, [this, reply, config]() {
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray responseBody = reply->readAll();
        const auto networkError = reply->error();
        const QString networkMessage = reply->errorString();
        reply->deleteLater();

        if (networkError != QNetworkReply::NoError) {
            emit failed(status ? QStringLiteral("API returned HTTP %1: %2").arg(status).arg(networkMessage)
                               : QStringLiteral("Network request failed: %1").arg(networkMessage));
            return;
        }

        QJsonParseError parseError;
        const auto doc = QJsonDocument::fromJson(responseBody, &parseError);
        const QString path = config.customJson ? config.responsePath
                                               : QStringLiteral("choices.0.message.content");
        const QJsonValue value = atPath(doc.isObject() ? QJsonValue(doc.object()) : QJsonValue(doc.array()), path);
        const QString text = value.toString().trimmed();
        if (parseError.error != QJsonParseError::NoError || text.isEmpty()) {
            emit failed(QStringLiteral("Response did not contain text at path: %1").arg(path));
            return;
        }
        emit completed(text);
    });
}

} // namespace zhixu
