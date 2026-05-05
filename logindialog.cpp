#include "logindialog.h"

#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QGraphicsDropShadowEffect>
#include <QMouseEvent>

// 固定登录密码（如需修改，直接改这里）
static const QString kFixedPassword = QStringLiteral("jzfk123");
// 最大失败次数，超过则关闭程序
static const int kMaxFailCount = 5;

LoginDialog::LoginDialog(QWidget *parent)
    : QDialog(parent)
    , m_passwordEdit(nullptr)
    , m_tipLabel(nullptr)
    , m_failCount(0)
    , m_dragging(false)
{
    setWindowTitle(QStringLiteral("用户登录"));
    setFixedSize(420, 480);
    // 无边框 + 透明背景，给卡片画圆角与阴影
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground);

    // === 卡片容器（圆角 + 阴影） ===
    QWidget *card = new QWidget(this);
    card->setObjectName("card");

    QGraphicsDropShadowEffect *shadow = new QGraphicsDropShadowEffect(card);
    shadow->setBlurRadius(40);
    shadow->setOffset(0, 4);
    shadow->setColor(QColor(0, 0, 0, 120));
    card->setGraphicsEffect(shadow);

    // === 顶部 logo + 标题 ===
    QLabel *logoLabel = new QLabel(QStringLiteral("◎"), card);
    logoLabel->setObjectName("logo");
    logoLabel->setAlignment(Qt::AlignCenter);
    logoLabel->setFixedHeight(80);

    QLabel *titleLabel = new QLabel(QStringLiteral("子阵控制系统"), card);
    titleLabel->setObjectName("title");
    titleLabel->setAlignment(Qt::AlignCenter);

    QLabel *subTitleLabel = new QLabel(QStringLiteral("Sub-Array Control System"), card);
    subTitleLabel->setObjectName("subtitle");
    subTitleLabel->setAlignment(Qt::AlignCenter);

    // === 输入框 ===
    QLabel *pwdLabel = new QLabel(QStringLiteral("密码"), card);
    pwdLabel->setObjectName("fieldLabel");

    m_passwordEdit = new QLineEdit(card);
    m_passwordEdit->setEchoMode(QLineEdit::Password);
    m_passwordEdit->setPlaceholderText(QStringLiteral("请输入登录密码"));
    m_passwordEdit->setFixedHeight(40);
    m_passwordEdit->setObjectName("pwdEdit");

    m_tipLabel = new QLabel(card);
    m_tipLabel->setObjectName("tip");
    m_tipLabel->setAlignment(Qt::AlignCenter);
    m_tipLabel->setFixedHeight(20);

    // === 按钮 ===
    QPushButton *loginBtn  = new QPushButton(QStringLiteral("登 录"), card);
    QPushButton *cancelBtn = new QPushButton(QStringLiteral("取消"), card);
    loginBtn->setDefault(true);
    loginBtn->setCursor(Qt::PointingHandCursor);
    cancelBtn->setCursor(Qt::PointingHandCursor);
    loginBtn->setObjectName("loginBtn");
    cancelBtn->setObjectName("cancelBtn");
    loginBtn->setFixedHeight(42);
    cancelBtn->setFixedHeight(42);

    QHBoxLayout *btnLayout = new QHBoxLayout();
    btnLayout->setSpacing(12);
    btnLayout->addWidget(cancelBtn, 1);
    btnLayout->addWidget(loginBtn,  2);

    // === 关闭按钮（右上角） ===
    QPushButton *closeBtn = new QPushButton(QStringLiteral("×"), card);
    closeBtn->setObjectName("closeBtn");
    closeBtn->setFixedSize(28, 28);
    closeBtn->setCursor(Qt::PointingHandCursor);

    QHBoxLayout *topBar = new QHBoxLayout();
    topBar->setContentsMargins(0, 0, 0, 0);
    topBar->addStretch();
    topBar->addWidget(closeBtn);

    // === 卡片内部布局 ===
    QVBoxLayout *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(36, 16, 36, 32);
    cardLayout->setSpacing(0);
    cardLayout->addLayout(topBar);
    cardLayout->addWidget(logoLabel);
    cardLayout->addSpacing(4);
    cardLayout->addWidget(titleLabel);
    cardLayout->addSpacing(6);
    cardLayout->addWidget(subTitleLabel);
    cardLayout->addSpacing(28);
    cardLayout->addWidget(pwdLabel);
    cardLayout->addSpacing(6);
    cardLayout->addWidget(m_passwordEdit);
    cardLayout->addSpacing(4);
    cardLayout->addWidget(m_tipLabel);
    cardLayout->addStretch();
    cardLayout->addLayout(btnLayout);

    // === 顶层布局：让卡片填满窗口（外面留出阴影空间） ===
    QVBoxLayout *outerLayout = new QVBoxLayout(this);
    outerLayout->setContentsMargins(20, 20, 20, 20);
    outerLayout->addWidget(card);

    // === 信号槽 ===
    connect(loginBtn,  &QPushButton::clicked, this, &LoginDialog::onLoginClicked);
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    connect(closeBtn,  &QPushButton::clicked, this, &QDialog::reject);
    connect(m_passwordEdit, &QLineEdit::returnPressed, this, &LoginDialog::onLoginClicked);

    // === QSS 样式表 ===
    setStyleSheet(R"(
        #card {
            background-color: #ffffff;
            border-radius: 14px;
        }
        #logo {
            color: #1e88e5;
            font-size: 56px;
            font-weight: bold;
        }
        #title {
            color: #1f2937;
            font-size: 22px;
            font-weight: bold;
            letter-spacing: 2px;
        }
        #subtitle {
            color: #9ca3af;
            font-size: 11px;
            letter-spacing: 1px;
        }
        #fieldLabel {
            color: #374151;
            font-size: 12px;
            font-weight: bold;
        }
        #pwdEdit {
            border: 1px solid #d1d5db;
            border-radius: 8px;
            padding-left: 12px;
            padding-right: 12px;
            font-size: 14px;
            color: #1f2937;
            background-color: #f9fafb;
            selection-background-color: #1e88e5;
        }
        #pwdEdit:focus {
            border: 1px solid #1e88e5;
            background-color: #ffffff;
        }
        #tip {
            color: #ef4444;
            font-size: 11px;
        }
        #loginBtn {
            background-color: #1e88e5;
            color: #ffffff;
            border: none;
            border-radius: 8px;
            font-size: 14px;
            font-weight: bold;
            letter-spacing: 4px;
        }
        #loginBtn:hover  { background-color: #1976d2; }
        #loginBtn:pressed{ background-color: #1565c0; }
        #cancelBtn {
            background-color: #ffffff;
            color: #6b7280;
            border: 1px solid #d1d5db;
            border-radius: 8px;
            font-size: 14px;
        }
        #cancelBtn:hover  { background-color: #f3f4f6; color: #374151; }
        #cancelBtn:pressed{ background-color: #e5e7eb; }
        #closeBtn {
            background-color: transparent;
            color: #9ca3af;
            border: none;
            border-radius: 14px;
            font-size: 18px;
            font-weight: bold;
        }
        #closeBtn:hover  { background-color: #fee2e2; color: #ef4444; }
        #closeBtn:pressed{ background-color: #fecaca; }
    )");
}

void LoginDialog::onLoginClicked()
{
    const QString input = m_passwordEdit->text();
    if (input == kFixedPassword) {
        accept();
        return;
    }

    ++m_failCount;
    if (m_failCount >= kMaxFailCount) {
        QMessageBox::critical(this, QStringLiteral("登录失败"),
                              QStringLiteral("密码错误次数过多，程序将退出。"));
        reject();
        return;
    }

    m_tipLabel->setText(QStringLiteral("密码错误，请重试（剩余 %1 次）")
                            .arg(kMaxFailCount - m_failCount));
    m_passwordEdit->selectAll();
    m_passwordEdit->setFocus();
}

// === 无边框窗口拖动支持 ===
void LoginDialog::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_dragging   = true;
        m_dragOffset = event->globalPos() - frameGeometry().topLeft();
        event->accept();
    }
    QDialog::mousePressEvent(event);
}

void LoginDialog::mouseMoveEvent(QMouseEvent *event)
{
    if (m_dragging && (event->buttons() & Qt::LeftButton)) {
        move(event->globalPos() - m_dragOffset);
        event->accept();
    }
    QDialog::mouseMoveEvent(event);
}

void LoginDialog::mouseReleaseEvent(QMouseEvent *event)
{
    m_dragging = false;
    QDialog::mouseReleaseEvent(event);
}
