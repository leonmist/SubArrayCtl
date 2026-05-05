#pragma once

#include <QMainWindow>
#include <array>

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class SerialWorker;
class QTimer;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    void on_bindButton_clicked();
    void on_sendButton_clicked();
    void on_sendRxPhaseButton_clicked();
    void on_sendTxPhaseButton_clicked();
    void on_sendAttenuationButton_clicked();
    void on_sendTrPowerButton_clicked();
    void on_sendTrSwitchButton_clicked();
    void on_selfTestEnableCheck_toggled(bool checked);
    void sendSelfTestOnce();
    void onSelfTestStatusReceived(quint16 trOkMask);
    void onSendFinished(bool ok, const QString &message);

private:
    QList<quint8> selectedFrequencyCodes() const;
    std::array<quint8, 16> rxPhaseCodesFromUi() const;
    quint8 rxPhaseChannelFromUi() const;
    std::array<quint8, 16> txPhaseCodesFromUi() const;
    quint8 txPhaseChannelFromUi() const;
    std::array<quint8, 16> attenuationCodesFromUi() const;
    bool trPowerOnFromUi() const;
    bool tryTrCountersFromUi(quint32 *outRx, quint32 *outTx, QString *errorMessage) const;
    std::array<quint8, 16> trSwitchBitsFromUi() const;

    Ui::MainWindow *ui;
    SerialWorker *m_worker;
    QTimer *m_selfTestTimer;
    bool m_bound = false;
};

