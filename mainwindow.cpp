#include "mainwindow.h"
#include "ui_mainwindow.h"

#include "serialworker.h"

#include <QMetaObject>
#include <QCheckBox>
#include <QComboBox>
#include <QList>
#include <QLineEdit>
#include <QLabel>
#include <QSpinBox>
#include <QTimer>
#include <QScrollArea>
#include <QGuiApplication>
#include <QScreen>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , m_worker(new SerialWorker(this))
    , m_selfTestTimer(new QTimer(this))
{
    ui->setupUi(this);

    // Protocol 06: default all TR switch checkboxes to checked (checked=开=0, unchecked=关=1)
    for (int tr = 1; tr <= 16; ++tr) {
        for (int ch = 1; ch <= 4; ++ch) {
            for (const QString &suffix : {QStringLiteral("Rx"), QStringLiteral("Tx")}) {
                const QString name = QStringLiteral("trSwitchTr%1%2%3Check").arg(tr).arg(suffix).arg(ch);
                auto *cb = centralWidget() ? centralWidget()->findChild<QCheckBox *>(name) : nullptr;
                if (cb)
                    cb->setChecked(true);
            }
        }
    }

    ui->statusLabel->setText(QStringLiteral("Select a serial port and click [Bind]"));

    connect(m_worker, &SerialWorker::sendFinished,
            this, &MainWindow::onSendFinished);
    connect(m_worker, &SerialWorker::selfTestStatusReceived,
            this, &MainWindow::onSelfTestStatusReceived);

    m_selfTestTimer->setInterval(1000);
    m_selfTestTimer->setTimerType(Qt::CoarseTimer);
    connect(m_selfTestTimer, &QTimer::timeout, this, &MainWindow::sendSelfTestOnce);

    // === 应用与登录界面一致的配色主题 ===
    // 主色：#1e88e5（科技蓝）；背景：#f3f4f6；卡片：#ffffff；文字：#1f2937 / #374151
    setStyleSheet(R"(
        /* ===== 全局背景 ===== */
        QMainWindow, QWidget#centralwidget {
            background-color: #f3f4f6;
            color: #1f2937;
            font-family: "Microsoft YaHei", "Segoe UI", sans-serif;
            font-size: 12px;
        }

        /* ===== 分组框（卡片化，紧凑版） ===== */
        QGroupBox {
            background-color: #ffffff;
            border: 1px solid #e5e7eb;
            border-radius: 8px;
            margin-top: 12px;
            padding: 4px 4px 4px 4px;
            font-weight: bold;
            color: #1e88e5;
        }
        QGroupBox::title {
            subcontrol-origin: margin;
            subcontrol-position: top left;
            left: 10px;
            padding: 1px 6px;
            background-color: #ffffff;
            border: 1px solid #e5e7eb;
            border-radius: 4px;
            color: #1e88e5;
        }

        /* ===== 按钮（紧凑版） ===== */
        QPushButton {
            background-color: #1e88e5;
            color: #ffffff;
            border: none;
            border-radius: 5px;
            padding: 3px 10px;
            font-weight: bold;
            min-height: 18px;
            min-width: 64px;
        }
        QPushButton:hover    { background-color: #1976d2; }
        QPushButton:pressed  { background-color: #1565c0; }
        QPushButton:disabled { background-color: #cbd5e1; color: #f9fafb; }

        /* ===== 文本输入（紧凑版） ===== */
        QLineEdit {
            border: 1px solid #d1d5db;
            border-radius: 5px;
            padding: 2px 6px;
            background-color: #ffffff;
            color: #1f2937;
            selection-background-color: #1e88e5;
            selection-color: #ffffff;
            min-height: 18px;
        }
        QLineEdit:focus    { border: 1px solid #1e88e5; }
        QLineEdit:disabled { background-color: #f3f4f6; color: #9ca3af; }

        /* ===== 数值输入（紧凑版） ===== */
        QSpinBox {
            border: 1px solid #d1d5db;
            border-radius: 5px;
            padding: 1px 2px 1px 6px;
            background-color: #ffffff;
            color: #1f2937;
            selection-background-color: #1e88e5;
            selection-color: #ffffff;
            min-height: 18px;
        }
        QSpinBox:focus    { border: 1px solid #1e88e5; }
        QSpinBox:disabled { background-color: #f3f4f6; color: #9ca3af; }

        /* ===== 下拉框（紧凑版） ===== */
        QComboBox {
            border: 1px solid #d1d5db;
            border-radius: 5px;
            padding: 2px 6px;
            background-color: #ffffff;
            color: #1f2937;
            min-height: 18px;
        }
        QComboBox:focus    { border: 1px solid #1e88e5; }
        QComboBox:disabled { background-color: #f3f4f6; color: #9ca3af; }
        QComboBox::drop-down {
            border: none;
            width: 18px;
        }
        QComboBox QAbstractItemView {
            border: 1px solid #d1d5db;
            border-radius: 6px;
            background-color: #ffffff;
            selection-background-color: #1e88e5;
            selection-color: #ffffff;
            outline: 0;
        }

        /* ===== 复选框（紧凑版） ===== */
        QCheckBox {
            color: #374151;
            spacing: 4px;
        }
        QCheckBox:disabled { color: #9ca3af; }

        /* ===== 普通标签 ===== */
        QLabel {
            color: #374151;
            background: transparent;
        }

        /* ===== 状态标签：底部信息条 ===== */
        QLabel#statusLabel {
            color: #1f2937;
            background-color: #ffffff;
            border: 1px solid #e5e7eb;
            border-radius: 5px;
            padding: 3px 8px;
            font-weight: bold;
        }
        QLabel#bindStatusLabel {
            color: #1e88e5;
            font-weight: bold;
            padding: 1px 4px;
        }

        /* ===== 滚动条（如有） ===== */
        QScrollBar:vertical {
            background: transparent;
            width: 10px;
            margin: 0;
        }
        QScrollBar::handle:vertical {
            background: #cbd5e1;
            border-radius: 5px;
            min-height: 24px;
        }
        QScrollBar::handle:vertical:hover { background: #94a3b8; }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
        QScrollBar:horizontal {
            background: transparent;
            height: 10px;
            margin: 0;
        }
        QScrollBar::handle:horizontal {
            background: #cbd5e1;
            border-radius: 5px;
            min-width: 24px;
        }
        QScrollBar::handle:horizontal:hover { background: #94a3b8; }
        QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; }
    )");

    // === 压缩所有 layout 的间距，让内容尽量在一屏内显示 ===
    const QList<QLayout*> allLayouts = findChildren<QLayout*>();
    for (QLayout *l : allLayouts) {
        l->setSpacing(4);
        int lm, tm, rm, bm;
        l->getContentsMargins(&lm, &tm, &rm, &bm);
        // 仅在原边距过大时收紧，避免破坏特殊设计
        l->setContentsMargins(qMin(lm, 6), qMin(tm, 6),
                              qMin(rm, 6), qMin(bm, 6));
    }

    // === 把整个内容包进可滚动区域：屏幕较小时也能完整查看底部 ===
    if (QWidget *origCentral = takeCentralWidget()) {
        auto *scrollArea = new QScrollArea(this);
        scrollArea->setWidget(origCentral);
        scrollArea->setWidgetResizable(true);
        scrollArea->setFrameShape(QFrame::NoFrame);
        scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        scrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        // 让滚动区域背景与主窗口一致
        scrollArea->setStyleSheet("QScrollArea, QScrollArea > QWidget > QWidget { background-color: #f3f4f6; }");
        setCentralWidget(scrollArea);
    }

    // === 设置合适的默认大小并居中显示（不超过屏幕可用区域） ===
    if (QScreen *screen = QGuiApplication::primaryScreen()) {
        const QRect avail = screen->availableGeometry();
        const int targetW = qMin(1000, avail.width()  - 60);
        const int targetH = qMin(900,  avail.height() - 60);
        resize(targetW, targetH);
        move(avail.center().x() - targetW / 2,
             avail.center().y() - targetH / 2);
    } else {
        resize(1000, 900);
    }
}

MainWindow::~MainWindow()
{
    delete ui;
}

QList<quint8> MainWindow::selectedFrequencyCodes() const
{
    // Checkbox names: freqCheck1..freqCheck11, mapping to control code 0x01..0x0B
    QList<quint8> codes;
    codes.reserve(11);

    for (int i = 1; i <= 11; ++i) {
        const QString objName = QStringLiteral("freqCheck%1").arg(i);
        auto *cb = centralWidget() ? centralWidget()->findChild<QCheckBox *>(objName) : nullptr;
        if (cb && cb->isChecked())
            codes.append(static_cast<quint8>(i));
    }
    return codes;
}

std::array<quint8, 16> MainWindow::rxPhaseCodesFromUi() const
{
    std::array<quint8, 16> codes{};
    // SpinBox names: rxTr1Spin..rxTr16Spin, each is 0..127
    for (int i = 1; i <= 16; ++i) {
        const QString objName = QStringLiteral("rxTr%1Spin").arg(i);
        auto *sb = centralWidget() ? centralWidget()->findChild<QSpinBox *>(objName) : nullptr;
        const int v = sb ? sb->value() : 0;
        codes[i - 1] = static_cast<quint8>(v) & 0x7F;
    }
    return codes;
}

std::array<quint8, 16> MainWindow::attenuationCodesFromUi() const
{
    std::array<quint8, 16> codes{};
    // SpinBox names: attTr1Spin..attTr16Spin, each is 0..127
    for (int i = 1; i <= 16; ++i) {
        const QString objName = QStringLiteral("attTr%1Spin").arg(i);
        auto *sb = centralWidget() ? centralWidget()->findChild<QSpinBox *>(objName) : nullptr;
        const int v = sb ? sb->value() : 0;
        codes[i - 1] = static_cast<quint8>(v) & 0x7F;
    }
    return codes;
}

quint8 MainWindow::rxPhaseChannelFromUi() const
{
    // Items: "0 - All", "1", "2", "3", "4" => index matches channel value
    return static_cast<quint8>(ui->rxChannelCombo ? ui->rxChannelCombo->currentIndex() : 0) & 0x07;
}

std::array<quint8, 16> MainWindow::txPhaseCodesFromUi() const
{
    std::array<quint8, 16> codes{};
    for (int i = 1; i <= 16; ++i) {
        const QString objName = QStringLiteral("txTr%1Spin").arg(i);
        auto *sb = centralWidget() ? centralWidget()->findChild<QSpinBox *>(objName) : nullptr;
        const int v = sb ? sb->value() : 0;
        codes[i - 1] = static_cast<quint8>(v) & 0x7F;
    }
    return codes;
}

quint8 MainWindow::txPhaseChannelFromUi() const
{
    auto *combo = centralWidget() ? centralWidget()->findChild<QComboBox *>(QStringLiteral("txChannelCombo")) : nullptr;
    return static_cast<quint8>(combo ? combo->currentIndex() : 0) & 0x07;
}

bool MainWindow::trPowerOnFromUi() const
{
    return ui->trPowerOnCheck ? ui->trPowerOnCheck->isChecked() : false;
}

bool MainWindow::tryTrCountersFromUi(quint32 *outRx, quint32 *outTx, QString *errorMessage) const
{
    if (!ui->trRxCounterEdit || !ui->trTxCounterEdit) {
        if (errorMessage)
            *errorMessage = QStringLiteral("TR counter input not found in UI");
        return false;
    }

    bool ok1 = false;
    bool ok2 = false;
    const qulonglong rx = ui->trRxCounterEdit->text().trimmed().toULongLong(&ok1, 10);
    const qulonglong tx = ui->trTxCounterEdit->text().trimmed().toULongLong(&ok2, 10);
    if (!ok1 || rx > 0xFFFFFFFFULL) {
        if (errorMessage)
            *errorMessage = QStringLiteral("Invalid RX counter (0..4294967295)");
        return false;
    }
    if (!ok2 || tx > 0xFFFFFFFFULL) {
        if (errorMessage)
            *errorMessage = QStringLiteral("Invalid TX counter (0..4294967295)");
        return false;
    }

    if (outRx)
        *outRx = static_cast<quint32>(rx);
    if (outTx)
        *outTx = static_cast<quint32>(tx);
    return true;
}

void MainWindow::on_bindButton_clicked()
{
    if (!m_bound) {
        const QString portName = ui->portCombo->currentText();
        const int baudRate = ui->baudRateCombo->currentText().toInt();

        m_worker->setPortName(portName);
        m_worker->setBaudRate(baudRate);
        m_bound = true;

        ui->portCombo->setEnabled(false);
        ui->baudRateCombo->setEnabled(false);
        ui->bindButton->setText(QStringLiteral("Unbind"));
        ui->bindStatusLabel->setText(QStringLiteral("Bound: %1 @ %2").arg(portName).arg(baudRate));

        ui->sendButton->setEnabled(true);
        ui->sendRxPhaseButton->setEnabled(true);
        ui->sendTxPhaseButton->setEnabled(true);
        ui->sendAttenuationButton->setEnabled(true);
        ui->sendTrPowerButton->setEnabled(true);
        ui->sendTrSwitchButton->setEnabled(true);
        ui->selfTestEnableCheck->setEnabled(true);

        ui->statusLabel->setText(QStringLiteral("Bound to %1 @ %2, listening...").arg(portName).arg(baudRate));
    } else {
        m_bound = false;
        m_selfTestTimer->stop();
        ui->selfTestEnableCheck->setChecked(false);

        ui->portCombo->setEnabled(true);
        ui->baudRateCombo->setEnabled(true);
        ui->bindButton->setText(QStringLiteral("Bind"));
        ui->bindStatusLabel->setText(QStringLiteral("Not Bound"));

        ui->sendButton->setEnabled(false);
        ui->sendRxPhaseButton->setEnabled(false);
        ui->sendTxPhaseButton->setEnabled(false);
        ui->sendAttenuationButton->setEnabled(false);
        ui->sendTrPowerButton->setEnabled(false);
        ui->sendTrSwitchButton->setEnabled(false);
        ui->selfTestEnableCheck->setEnabled(false);

        ui->statusLabel->setText(QStringLiteral("Unbound. Select a port and click [Bind]"));
    }
}

void MainWindow::on_sendButton_clicked()
{
    const QList<quint8> codes = selectedFrequencyCodes();
    if (codes.isEmpty()) {
        ui->statusLabel->setText(QStringLiteral("FAIL: No frequency selected"));
        return;
    }

    QByteArray multiFrame;
    for (quint8 code : codes) {
        const QByteArray data(1, static_cast<char>(code & 0x7F));
        QString err;
        const QByteArray frame = SerialWorker::buildProtocolFrame(
            static_cast<quint8>(SerialWorker::TrFunction::SetWorkFrequency),
            data,
            &err);
        if (frame.isEmpty()) {
            ui->statusLabel->setText(QStringLiteral("FAIL: %1").arg(err.isEmpty() ? QStringLiteral("Build frame failed") : err));
            return;
        }
        multiFrame.append(frame);
    }

    ui->statusLabel->setText(QStringLiteral("Sending %1 frame(s)...").arg(codes.size()));
    m_worker->enqueueSend(multiFrame);
}

void MainWindow::on_sendRxPhaseButton_clicked()
{
    const quint8 channel = rxPhaseChannelFromUi();
    const std::array<quint8, 16> codes = rxPhaseCodesFromUi();
    ui->statusLabel->setText(QStringLiteral("Sending RX phase (02H)..."));
    m_worker->enqueueSetRxPhaseCodes(codes, channel);
}

void MainWindow::on_sendTxPhaseButton_clicked()
{
    const quint8 channel = txPhaseChannelFromUi();
    const std::array<quint8, 16> codes = txPhaseCodesFromUi();
    ui->statusLabel->setText(QStringLiteral("Sending TX phase (03H)..."));
    m_worker->enqueueSetTxPhaseCodes(codes, channel);
}

void MainWindow::on_sendAttenuationButton_clicked()
{
    const std::array<quint8, 16> codes = attenuationCodesFromUi();
    ui->statusLabel->setText(QStringLiteral("Sending attenuation (04H)..."));
    m_worker->enqueueSetAttenuationCodes(codes);
}

void MainWindow::on_sendTrPowerButton_clicked()
{
    quint32 rx = 0;
    quint32 tx = 0;
    QString err;
    if (!tryTrCountersFromUi(&rx, &tx, &err)) {
        ui->statusLabel->setText(QStringLiteral("FAIL: %1").arg(err));
        return;
    }

    const bool on = trPowerOnFromUi();
    if (on && (rx == 0 || tx == 0)) {
        ui->statusLabel->setText(QStringLiteral("FAIL: TR ON requires RX and TX counters non-zero"));
        return;
    }

    ui->statusLabel->setText(QStringLiteral("Sending TR power (05H)..."));
    m_worker->enqueueSetTrPower(on, rx, tx);
}

std::array<quint8, 16> MainWindow::trSwitchBitsFromUi() const
{
    // 8 bits per TR: even bits = RX (D0,D2,D4,D6), odd bits = TX (D1,D3,D5,D7). 0=开, 1=关.
    // Default all checked(开=0); unchecked = 关(1).
    std::array<quint8, 16> trBits{};
    for (int tr = 1; tr <= 16; ++tr) {
        quint8 v = 0xFF; // default all 关(1), cleared below for checked boxes
        for (int ch = 1; ch <= 4; ++ch) {
            const int rxBit = (ch - 1) * 2;     // 0,2,4,6
            const int txBit = (ch - 1) * 2 + 1; // 1,3,5,7
            auto *rxCb = centralWidget() ? centralWidget()->findChild<QCheckBox *>(
                QStringLiteral("trSwitchTr%1Rx%2Check").arg(tr).arg(ch)) : nullptr;
            auto *txCb = centralWidget() ? centralWidget()->findChild<QCheckBox *>(
                QStringLiteral("trSwitchTr%1Tx%2Check").arg(tr).arg(ch)) : nullptr;
            if (rxCb && rxCb->isChecked())
                v &= ~static_cast<quint8>(1U << rxBit); // checked=开=0
            if (txCb && txCb->isChecked())
                v &= ~static_cast<quint8>(1U << txBit); // checked=开=0
        }
        trBits[tr - 1] = v;
    }
    return trBits;
}

void MainWindow::on_sendTrSwitchButton_clicked()
{
    const std::array<quint8, 16> trBits = trSwitchBitsFromUi();
    ui->statusLabel->setText(QStringLiteral("Sending RX/TX switch (06H)..."));
    m_worker->enqueueSetRxTxSwitch(trBits);
}

void MainWindow::on_selfTestEnableCheck_toggled(bool checked)
{
    if (checked) {
        ui->statusLabel->setText(QStringLiteral("Self-test query enabled (1s)..."));
        sendSelfTestOnce();
        m_selfTestTimer->start();
    } else {
        m_selfTestTimer->stop();
        ui->statusLabel->setText(QStringLiteral("Self-test query disabled"));
    }
}

void MainWindow::sendSelfTestOnce()
{
    m_worker->enqueueSelfTestQuery();
}

void MainWindow::onSelfTestStatusReceived(quint16 trOkMask)
{
    auto setLabel = [this](int trIndex1Based, bool ok) {
        const QString objName = QStringLiteral("trStatus%1Label").arg(trIndex1Based);
        auto *label = centralWidget() ? centralWidget()->findChild<QLabel *>(objName) : nullptr;
        if (!label)
            return;
        label->setText(QStringLiteral("TR%1: %2").arg(trIndex1Based).arg(ok ? QStringLiteral("OK") : QStringLiteral("FAIL")));
        label->setStyleSheet(ok ? QStringLiteral("QLabel { color: #16a34a; font-weight: bold; }")
                                : QStringLiteral("QLabel { color: #ef4444; font-weight: bold; }"));
    };

    for (int i = 1; i <= 16; ++i) {
        const bool ok = ((trOkMask >> (i - 1)) & 0x1) != 0;
        setLabel(i, ok);
    }
}

void MainWindow::onSendFinished(bool ok, const QString &message)
{
    ui->statusLabel->setText(ok ? (QStringLiteral("OK: ") + message)
                                : (QStringLiteral("FAIL: ") + message));
}

