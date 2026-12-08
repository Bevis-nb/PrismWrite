#include "zhixu/chatcompletionclient.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>

class ChatCompletionClientTest final : public QObject {
    Q_OBJECT

private slots:
    void customJsonTemplateAndResponsePath() {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        QByteArray capturedBody;
        QByteArray capturedHeaders;
        connect(&server, &QTcpServer::newConnection, &server, [&] {
            auto *socket = server.nextPendingConnection();
            auto buffer = QSharedPointer<QByteArray>::create();
            connect(socket, &QTcpSocket::readyRead, socket, [socket, buffer, &capturedBody, &capturedHeaders] {
                *buffer += socket->readAll();
                const qsizetype headerEnd = buffer->indexOf("\r\n\r\n");
                if (headerEnd < 0) return;
                const QByteArray headers = buffer->left(headerEnd);
                capturedHeaders = headers;
                const QByteArray lengthPrefix("content-length:");
                qsizetype contentLength = 0;
                for (const QByteArray &line : headers.split('\n')) {
                    if (line.trimmed().toLower().startsWith(lengthPrefix))
                        contentLength = line.mid(line.indexOf(':') + 1).trimmed().toLongLong();
                }
                const qsizetype bodyStart = headerEnd + 4;
                if (buffer->size() < bodyStart + contentLength) return;
                capturedBody = buffer->mid(bodyStart, contentLength);
                const QByteArray body(R"({"payload":{"answer":"保留作者自己的表达"}})");
                socket->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: "
                              + QByteArray::number(body.size())
                              + "\r\nConnection: close\r\n\r\n" + body);
                socket->disconnectFromHost();
            });
        });

        zhixu::ChatCompletionClient client;
        QSignalSpy completed(&client, &zhixu::ChatCompletionClient::completed);
        QSignalSpy failed(&client, &zhixu::ChatCompletionClient::failed);
        QVERIFY(completed.isValid());
        QVERIFY(failed.isValid());

        zhixu::ChatCompletionConfig config;
        config.endpoint = QUrl(QStringLiteral("http://127.0.0.1:%1/rewrite").arg(server.serverPort()));
        config.model = QStringLiteral("demo-model");
        config.apiKey = QStringLiteral("test-secret");
        config.extraHeaders.insert(QStringLiteral("X-API-Key"), QStringLiteral("Bearer {{apiKey}}"));
        config.customJson = true;
        config.requestTemplate = QStringLiteral(R"({"model":{{model}},"input":{{user}},"system":{{system}},"temperature":{{temperature}}})");
        config.responsePath = QStringLiteral("payload.answer");

        client.complete(config, QStringLiteral("preserve my own voice"), QStringLiteral("原文，含有\"引号\""));
        QTRY_COMPARE_WITH_TIMEOUT(completed.size(), 1, 3000);
        QCOMPARE(failed.size(), 0);
        QCOMPARE(completed.takeFirst().at(0).toString(), QStringLiteral("保留作者自己的表达"));

        const auto sent = QJsonDocument::fromJson(capturedBody).object();
        QCOMPARE(sent.value(QStringLiteral("model")).toString(), QStringLiteral("demo-model"));
        QCOMPARE(sent.value(QStringLiteral("input")).toString(), QStringLiteral("原文，含有\"引号\""));
        QCOMPARE(sent.value(QStringLiteral("system")).toString(), QStringLiteral("preserve my own voice"));
        QVERIFY(sent.value(QStringLiteral("temperature")).isDouble());
        QVERIFY(capturedHeaders.toLower().contains("x-api-key: bearer test-secret"));
    }

    void invalidCustomTemplateFailsBeforeRequest() {
        zhixu::ChatCompletionClient client;
        QSignalSpy failed(&client, &zhixu::ChatCompletionClient::failed);
        zhixu::ChatCompletionConfig config;
        config.endpoint = QUrl(QStringLiteral("http://127.0.0.1:1/completion"));
        config.model = QStringLiteral("demo-model");
        config.customJson = true;
        config.requestTemplate = QStringLiteral("not-json");
        client.complete(config, QStringLiteral("system"), QStringLiteral("text"));
        QCOMPARE(failed.size(), 1);
        QVERIFY(failed.first().at(0).toString().contains(QStringLiteral("valid JSON")));
    }
};

QTEST_GUILESS_MAIN(ChatCompletionClientTest)
#include "test_chatcompletionclient.moc"
