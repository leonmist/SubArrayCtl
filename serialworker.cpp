#include "serialworker.h"
#include "serialworkerimpl.h"

#include <QSerialPortInfo>
#include <QThread>
#include <QMetaObject>
#include <QtGlobal>

SerialWorker::SerialWorker(QObject *parent)
    : QObject(parent)
    , m_thread(new QThread(this))
    , m_impl(new SerialWorkerImpl())
    , m_baudRate(115200)
{
    m_impl->moveToThread(m_thread);

    connect(m_thread, &QThread::finished, m_impl, &QObject::deleteLater);
    connect(m_impl, &SerialWorkerImpl::sendFinished, this, &SerialWorker::sendFinished);
    connect(m_impl, &SerialWorkerImpl::selfTestStatusReceived, this, &SerialWorker::selfTestStatusReceived);

    m_thread->start();

    QMetaObject::invokeMethod(m_impl, "configure", Qt::QueuedConnection,
                              Q_ARG(QString, m_portName),
                              Q_ARG(int, m_baudRate));
}

SerialWorker::~SerialWorker()
{
    if (m_thread->isRunning()) {
        m_thread->quit();
        m_thread->wait(1500);
    }
}

void SerialWorker::setPortName(const QString &portName)
{
    m_portName = portName;
    if (m_impl) {
        QMetaObject::invokeMethod(m_impl, "configure", Qt::QueuedConnection,
                                  Q_ARG(QString, m_portName),
                                  Q_ARG(int, m_baudRate));
    }
}

void SerialWorker::setBaudRate(int baudRate)
{
    m_baudRate = baudRate;
    if (m_impl) {
        QMetaObject::invokeMethod(m_impl, "configure", Qt::QueuedConnection,
                                  Q_ARG(QString, m_portName),
                                  Q_ARG(int, m_baudRate));
    }
}

void SerialWorker::enqueueSend(const QByteArray &payload)
{
    if (!m_impl) {
        emit sendFinished(false, QStringLiteral("Worker not initialized"));
        return;
    }
    QMetaObject::invokeMethod(m_impl, "sendPayload", Qt::QueuedConnection,
                              Q_ARG(QByteArray, payload));
}

QByteArray SerialWorker::buildProtocolFrame(quint8 functionCode, const QByteArray &data, QString *errorMessage)
{
    // Frame: 0xAA | LEN | FUNC | DATA... | CHK | 0xA5
    // LEN = bytes(FUNC + DATA + CHK) = 1 + N + 1
    // Bit7 of all bytes except 0xAA/0xA5 must be 0 (mask 0x7F)
    // CHK = ( - (LEN + FUNC + DATA bytes) ) & 0x7F

    const int infoLen = 1 + data.size() + 1;
    if (infoLen <= 0 || infoLen > 0x7F) {
        if (errorMessage)
            *errorMessage = QStringLiteral("Invalid info length %1 (must be 1..127)").arg(infoLen);
        return {};
    }

    const quint8 len = static_cast<quint8>(infoLen) & 0x7F;
    const quint8 func = functionCode & 0x7F;

    quint16 sum = 0;
    sum += len;
    sum += func;

    QByteArray maskedData;
    maskedData.reserve(data.size());
    for (unsigned char c : data) {
        const quint8 b = static_cast<quint8>(c) & 0x7F;
        maskedData.append(static_cast<char>(b));
        sum += b;
    }

    const quint8 chk = static_cast<quint8>(-static_cast<qint16>(sum)) & 0x7F;

    QByteArray frame;
    frame.reserve(1 + 1 + 1 + maskedData.size() + 1 + 1);
    frame.append(static_cast<char>(0xAA));
    frame.append(static_cast<char>(len));
    frame.append(static_cast<char>(func));
    frame.append(maskedData);
    frame.append(static_cast<char>(chk));
    frame.append(static_cast<char>(0xA5));
    return frame;
}

void SerialWorker::enqueueProtocolFrame(quint8 functionCode, const QByteArray &data)
{
    QString err;
    const QByteArray frame = buildProtocolFrame(functionCode, data, &err);
    if (frame.isEmpty()) {
        emit sendFinished(false, err.isEmpty() ? QStringLiteral("Build frame failed") : err);
        return;
    }
    enqueueSend(frame);
}

bool SerialWorker::tryWorkFrequencyCodeFromGHz(double ghz, quint8 *outControlCode)
{
    // Table provided by spec: code 0x01..0x0B maps to 9.00..10.00 GHz step 0.10
    // Avoid floating errors by working in deci-GHz.
    const int deci = qRound(ghz * 10.0);
    if (deci < 90 || deci > 100)
        return false;

    const int step = deci - 90; // 0..10
    const int code = step + 1;  // 1..11
    if (outControlCode)
        *outControlCode = static_cast<quint8>(code);
    return true;
}

void SerialWorker::enqueueSetWorkFrequencyCode(quint8 controlCode)
{
    const quint8 code7 = controlCode & 0x7F;
    if (code7 == 0 || code7 > 0x0B) {
        emit sendFinished(false, QStringLiteral("Invalid frequency control code %1 (valid 1..11)").arg(code7));
        return;
    }

    const QByteArray data(1, static_cast<char>(code7)); // D7 is 0 automatically
    enqueueProtocolFrame(static_cast<quint8>(TrFunction::SetWorkFrequency), data);
}

void SerialWorker::enqueueSetWorkFrequencyGHz(double ghz)
{
    quint8 code = 0;
    if (!tryWorkFrequencyCodeFromGHz(ghz, &code)) {
        emit sendFinished(false, QStringLiteral("Unsupported frequency %1 GHz (supported 9.00..10.00 step 0.10)").arg(ghz, 0, 'f', 2));
        return;
    }
    enqueueSetWorkFrequencyCode(code);
}

QByteArray SerialWorker::buildRxPhaseData(const std::array<quint8, 16> &tr1ToTr16Codes, quint8 channel, QString *errorMessage)
{
    // Spec layout uses 17 bytes (each byte bit7 must be 0):
    // byte0: 0 0 0 0 0 D114 D113 D112  => bits0..2 = channel (0..4)
    // byte1: 0 D111 ... D105            => TR16 code (7 bits)
    // ...
    // byte16: 0 D6 ... D0               => TR1 code (7 bits)
    const quint8 ch = channel & 0x07;
    if (ch > 4) {
        if (errorMessage)
            *errorMessage = QStringLiteral("Invalid channel %1 (valid 0..4)").arg(ch);
        return {};
    }

    QByteArray data;
    data.reserve(17);
    data.append(static_cast<char>(ch)); // bit7 is 0, bits3..6 are 0

    // Append TR16..TR1
    for (int tr = 16; tr >= 1; --tr) {
        const quint8 code7 = tr1ToTr16Codes[tr - 1] & 0x7F;
        data.append(static_cast<char>(code7));
    }
    return data;
}

void SerialWorker::enqueueSetRxPhaseCodes(const std::array<quint8, 16> &tr1ToTr16Codes, quint8 channel)
{
    QString err;
    const QByteArray data = buildRxPhaseData(tr1ToTr16Codes, channel, &err);
    if (data.isEmpty()) {
        emit sendFinished(false, err.isEmpty() ? QStringLiteral("Build RX phase data failed") : err);
        return;
    }
    enqueueProtocolFrame(static_cast<quint8>(TrFunction::SetRxPhase), data);
}

QByteArray SerialWorker::buildTxPhaseData(const std::array<quint8, 16> &tr1ToTr16Codes, quint8 channel, QString *errorMessage)
{
    // Spec layout (03H) is identical to 02H:
    // byte0: 0 0 0 0 0 D114 D113 D112  => bits0..2 = channel (0..4)
    // byte1: 0 D111 ... D105            => TR16 code (7 bits)
    // ...
    // byte16: 0 D6 ... D0               => TR1 code (7 bits)
    const quint8 ch = channel & 0x07;
    if (ch > 4) {
        if (errorMessage)
            *errorMessage = QStringLiteral("Invalid channel %1 (valid 0..4)").arg(ch);
        return {};
    }

    QByteArray data;
    data.reserve(17);
    data.append(static_cast<char>(ch));

    for (int tr = 16; tr >= 1; --tr) {
        const quint8 code7 = tr1ToTr16Codes[tr - 1] & 0x7F;
        data.append(static_cast<char>(code7));
    }
    return data;
}

void SerialWorker::enqueueSetTxPhaseCodes(const std::array<quint8, 16> &tr1ToTr16Codes, quint8 channel)
{
    QString err;
    const QByteArray data = buildTxPhaseData(tr1ToTr16Codes, channel, &err);
    if (data.isEmpty()) {
        emit sendFinished(false, err.isEmpty() ? QStringLiteral("Build TX phase data failed") : err);
        return;
    }
    enqueueProtocolFrame(static_cast<quint8>(TrFunction::SetTxPhase), data);
}

QByteArray SerialWorker::buildAttenuationData(const std::array<quint8, 16> &tr1ToTr16Codes)
{
    // Spec layout uses 16 bytes (each byte bit7 must be 0):
    // byte0: 0 D111..D105 => TR16 attenuation code (7 bits)
    // ...
    // byte15: 0 D6..D0    => TR1 attenuation code (7 bits)
    QByteArray data;
    data.reserve(16);
    for (int tr = 16; tr >= 1; --tr) {
        const quint8 code7 = tr1ToTr16Codes[tr - 1] & 0x7F;
        data.append(static_cast<char>(code7));
    }
    return data;
}

void SerialWorker::enqueueSetAttenuationCodes(const std::array<quint8, 16> &tr1ToTr16Codes)
{
    const QByteArray data = buildAttenuationData(tr1ToTr16Codes);
    enqueueProtocolFrame(static_cast<quint8>(TrFunction::SetAttenuation), data);
}

QByteArray SerialWorker::buildTrPowerData(bool powerOn, quint32 rxCounter, quint32 txCounter, QString *errorMessage)
{
    if (powerOn) {
        if (rxCounter == 0 || txCounter == 0) {
            if (errorMessage)
                *errorMessage = QStringLiteral("TR ON requires non-zero RX and TX counters");
            return {};
        }
    }

    auto bitAt = [powerOn, rxCounter, txCounter](int dIndex) -> bool {
        if (dIndex >= 0 && dIndex <= 31) {
            return ((rxCounter >> dIndex) & 0x1U) != 0;
        }
        if (dIndex >= 32 && dIndex <= 63) {
            return ((txCounter >> (dIndex - 32)) & 0x1U) != 0;
        }
        if (dIndex == 64) {
            return powerOn;
        }
        return false;
    };

    // 10 bytes:
    // byte0: 0 0 0 0 0 0 D64 D63  => bit0=D63, bit1=D64
    // byte1: 0 D62..D56
    // ...
    // byte9: 0 D6..D0
    QByteArray data;
    data.reserve(10);

    quint8 b0 = 0;
    if (bitAt(63)) b0 |= 0x01;
    if (bitAt(64)) b0 |= 0x02;
    data.append(static_cast<char>(b0));

    for (int byteIndex = 1; byteIndex <= 9; ++byteIndex) {
        const int dStart = 63 - (byteIndex * 7); // 56,49,...,0
        quint8 v = 0;
        for (int bit = 0; bit < 7; ++bit) {
            if (bitAt(dStart + bit))
                v |= static_cast<quint8>(1U << bit);
        }
        data.append(static_cast<char>(v & 0x7F));
    }

    return data;
}

void SerialWorker::enqueueSetTrPower(bool powerOn, quint32 rxCounter, quint32 txCounter)
{
    QString err;
    const QByteArray data = buildTrPowerData(powerOn, rxCounter, txCounter, &err);
    if (data.isEmpty()) {
        emit sendFinished(false, err.isEmpty() ? QStringLiteral("Build TR power data failed") : err);
        return;
    }
    enqueueProtocolFrame(static_cast<quint8>(TrFunction::SetTrPower), data);
}

QByteArray SerialWorker::buildRxTxSwitchData(const std::array<quint8, 16> &trBits)
{
    // Spec 06H data layout — 19 bytes, each byte bit7 = 0:
    //   byte 0 : 0 0 0 0 0 0 D127 D126   (bit0=D126, bit1=D127)
    //   byte 1 : 0 D125 D124 ... D119     (bit0=D119 .. bit6=D125)
    //   ...
    //   byte18 : 0 D6  D5  D4  D3  D2  D1  D0  (bit0=D0 .. bit6=D6)
    //
    // D0-D127: TR1=D0-D7, TR2=D8-D15, ..., TR16=D120-D127.
    // trBits[n] holds the 8-bit switch mask for TRn+1 (even bits=RX, odd bits=TX). 0=开, 1=关.
    auto bitAt = [&trBits](int k) -> quint8 {
        if (k < 0 || k > 127) return 0;
        return (trBits[k >> 3] >> (k & 7)) & 1;
    };

    QByteArray data;
    data.reserve(19);

    // byte 0: only D126 and D127
    quint8 b0 = static_cast<quint8>((bitAt(127) << 1) | bitAt(126));
    data.append(static_cast<char>(b0 & 0x7F));

    // bytes 1-18: 7 data bits each, ascending D index per bit position
    // byte i covers D[119 - (i-1)*7] .. D[125 - (i-1)*7]  (i=1..18)
    for (int byteIndex = 1; byteIndex <= 18; ++byteIndex) {
        const int dStart = 119 - (byteIndex - 1) * 7;
        quint8 v = 0;
        for (int i = 0; i < 7; ++i)
            v |= static_cast<quint8>(bitAt(dStart + i) << i);
        data.append(static_cast<char>(v & 0x7F));
    }

    return data;
}

void SerialWorker::enqueueSetRxTxSwitch(const std::array<quint8, 16> &trBits)
{
    const QByteArray data = buildRxTxSwitchData(trBits);
    enqueueProtocolFrame(static_cast<quint8>(TrFunction::SetRxTxSwitch), data);
}

void SerialWorker::enqueueSelfTestQuery()
{
    const QByteArray data(1, static_cast<char>(0x01)); // D0=1
    enqueueProtocolFrame(static_cast<quint8>(TrFunction::SelfTestQuery), data);
}

// (No manual .moc include needed; SerialWorkerImpl lives in header and is automoc'd.)

