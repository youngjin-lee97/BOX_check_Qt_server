#include <QCoreApplication>
#include <QTcpServer>
#include <QTcpSocket>
#include <QJsonDocument>
#include <QJsonObject>
#include <QFile>
#include <QDateTime>
#include <QDir>
#include <QDebug>

QTcpSocket* g_mfcSocket = nullptr;

int main(int argc, char *argv[])
{
    QCoreApplication a(argc, argv);

    // 절대 경로 설정
    QString basePath = "C:/BoxCheck/captures";
    QDir().mkpath(basePath); // 폴더 없으면 생성

    // 1) Python 제어 서버(5000) 연결
    QTcpSocket pythonCtrlSocket;
    pythonCtrlSocket.connectToHost("172.16.5.141", 5000);
    if (pythonCtrlSocket.waitForConnected(3000))
        qDebug() << "Python 제어 서버 연결 성공 (5000)";
    else
        qDebug() << "Python 제어 서버 연결 실패";

    // 2) MFC → QT 제어 수신 서버
    QTcpServer mfcServer;
    if (!mfcServer.listen(QHostAddress::Any, 5000)) {
        qDebug() << "MFC 서버 시작 실패:" << mfcServer.errorString();
        return -1;
    }
    qDebug() << "MFC 서버 포트 5000 대기중";

    QObject::connect(&mfcServer, &QTcpServer::newConnection, [&]() {
        g_mfcSocket = mfcServer.nextPendingConnection();
        qDebug() << "[MFC] 연결됨:" << g_mfcSocket->peerAddress().toString();

        QObject::connect(g_mfcSocket, &QTcpSocket::readyRead, [=, &pythonCtrlSocket]() {
            QString msg = QString::fromUtf8(g_mfcSocket->readAll()).replace(u'\0', "").trimmed();
            qDebug() << "[MFC] 수신:" << msg;

            if ((msg == "분류시작" || msg == "정지")
                && pythonCtrlSocket.state() == QAbstractSocket::ConnectedState) {
                pythonCtrlSocket.write(msg.toUtf8());
                pythonCtrlSocket.flush();
                qDebug() << "[QT→Python] 전달:" << msg;
            } else {
                qDebug() << "알 수 없는 명령:" << msg;
            }
        });

        g_mfcSocket->write("Qt server: connected\n");
    });

    // 3) Python → QT Raw Binary 수신 서버
    QTcpServer pyEventServer;
    if (!pyEventServer.listen(QHostAddress::Any, 6000)) {
        qDebug() << "Python 이벤트 서버 시작 실패:" << pyEventServer.errorString();
        return -1;
    }
    qDebug() << "Python 이벤트 서버 포트 6000 대기중";

    QObject::connect(&pyEventServer, &QTcpServer::newConnection, [&]() {
        QTcpSocket* pySender = pyEventServer.nextPendingConnection();
        qDebug() << "[Python] 이벤트 연결됨:" << pySender->peerAddress().toString();

        static quint32 jsonLen = 0;
        static quint32 imgLen = 0;
        static bool headerReceived = false;
        static QByteArray buffer;

        QObject::connect(pySender, &QTcpSocket::readyRead, [=]() mutable {
            buffer += pySender->readAll();

            if (!headerReceived && buffer.size() >= 8) {
                QDataStream headerStream(buffer.left(8));
                headerStream.setByteOrder(QDataStream::BigEndian);
                headerStream >> jsonLen >> imgLen;
                buffer.remove(0, 8);
                headerReceived = true;
            }

            if (headerReceived && buffer.size() >= (jsonLen + imgLen)) {
                QByteArray jsonData = buffer.left(jsonLen);
                buffer.remove(0, jsonLen);
                QByteArray imgData = buffer.left(imgLen);
                buffer.remove(0, imgLen);
                headerReceived = false;

                QJsonParseError err;
                QJsonDocument doc = QJsonDocument::fromJson(jsonData, &err);
                if (err.error != QJsonParseError::NoError) {
                    qDebug() << "JSON 파싱 실패:" << err.errorString();
                    return;
                }

                QJsonObject o = doc.object();
                QString size = o.value("size").toString();
                int defect = o.value("defect").toInt();
                QString time = o.value("time").toString();

                // ✅ 파일명 안전화
                QString safeTime = time;
                safeTime.replace(":", "-");
                safeTime.replace(" ", "_");

                QString fileName = basePath + "/" + safeTime + ".jpg";
                QFile file(fileName);
                if (file.open(QIODevice::WriteOnly)) {
                    file.write(imgData);
                    file.close();
                    qDebug() << "이미지 저장 완료:" << fileName;
                }

                qDebug() << "[수신 완료] 시간:" << time << "| 사이즈:" << size << "| 불량:" << defect;

                if (g_mfcSocket && g_mfcSocket->state() == QAbstractSocket::ConnectedState) {
                    QString msg = QString("%1,%2,%3\n")
                    .arg(time)
                        .arg(size)
                        .arg(defect);
                    g_mfcSocket->write(msg.toUtf8());
                    g_mfcSocket->flush();
                    qDebug() << "[QT→MFC] 전송:" << msg;
                }
            }
        });

        QObject::connect(pySender, &QTcpSocket::disconnected, [=]() {
            pySender->deleteLater();
            buffer.clear();
            headerReceived = false;
        });
    });

    return a.exec();
}
