#ifndef LOGINDIALOG_H
#define LOGINDIALOG_H

#include <QDialog>
#include <QPoint>

class QLineEdit;
class QLabel;

class LoginDialog : public QDialog
{
    Q_OBJECT
public:
    explicit LoginDialog(QWidget *parent = nullptr);

protected:
    // 无边框窗口的鼠标拖动支持
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private slots:
    void onLoginClicked();

private:
    QLineEdit *m_passwordEdit;
    QLabel    *m_tipLabel;
    int        m_failCount;

    bool       m_dragging;
    QPoint     m_dragOffset;
};

#endif // LOGINDIALOG_H
