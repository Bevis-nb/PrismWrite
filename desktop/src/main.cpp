#include <QApplication>
#include <QCommandLineParser>
#include <QTimer>
#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QClipboard>
#include <QStyle>
#include <QStatusBar>
#include <QPushButton>
#include <QSettings>
#include <QStackedWidget>
#include <QTextEdit>
#include <QVBoxLayout>
#include <QWidget>
#include <QScrollArea>
#include <QDateTime>
#include <QFileDialog>
#include <QFile>
#include <QSplitter>
#include <QCheckBox>
#include <QJsonParseError>
#include "zhixu/chatcompletionclient.h"

namespace {

QLabel *label(const QString &text, const QString &objectName = {}) {
    auto *widget = new QLabel(text);
    if (!objectName.isEmpty()) widget->setObjectName(objectName);
    widget->setWordWrap(true);
    return widget;
}

QFrame *card() {
    auto *frame = new QFrame;
    frame->setProperty("card", true);
    frame->setFrameShape(QFrame::NoFrame);
    return frame;
}

QPushButton *button(const QString &text, bool primary = false) {
    auto *b = new QPushButton(text);
    b->setProperty("primary", primary);
    b->setCursor(Qt::PointingHandCursor);
    b->setMinimumHeight(34);
    return b;
}

class ActivityChart final : public QWidget {
public:
    explicit ActivityChart(QWidget *parent = nullptr) : QWidget(parent) { setMinimumHeight(150); }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r = rect().adjusted(8, 8, -8, -20);
        p.setPen(QPen(QColor("#303638"), 1, Qt::DashLine));
        for (int i = 0; i < 4; ++i) {
            const qreal y = r.top() + i * r.height() / 3.0;
            p.drawLine(QPointF(r.left(), y), QPointF(r.right(), y));
        }
        QPainterPath path;
        const QVector<QPointF> pts{{r.left(), r.height()*.80+r.top()}, {r.width()*.12+r.left(), r.height()*.64+r.top()},
            {r.width()*.22+r.left(), r.height()*.72+r.top()}, {r.width()*.34+r.left(), r.height()*.51+r.top()},
            {r.width()*.46+r.left(), r.height()*.60+r.top()}, {r.width()*.58+r.left(), r.height()*.40+r.top()},
            {r.width()*.70+r.left(), r.height()*.49+r.top()}, {r.width()*.82+r.left(), r.height()*.22+r.top()},
            {r.width()*.91+r.left(), r.height()*.37+r.top()}, {r.right(), r.height()*.12+r.top()}};
        path.moveTo(pts.first());
        for (int i = 1; i < pts.size(); ++i) path.lineTo(pts[i]);
        QPainterPath fill = path;
        fill.lineTo(r.bottomRight()); fill.lineTo(r.bottomLeft()); fill.closeSubpath();
        p.fillPath(fill, QColor(176, 241, 104, 25));
        p.setPen(QPen(QColor("#aef16e"), 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPath(path);
        p.setPen(QColor("#78817d"));
        const QStringList days{QStringLiteral("周一"),QStringLiteral("周二"),QStringLiteral("周三"),QStringLiteral("周四"),QStringLiteral("周五"),QStringLiteral("周六"),QStringLiteral("周日")};
        for (int i = 0; i < days.size(); ++i) {
            const qreal x = r.left() + i * r.width() / 6.0;
            p.drawText(QRectF(x - 18, r.bottom() + 5, 36, 14), Qt::AlignCenter, days[i]);
        }
    }
};

class MainWindow final : public QMainWindow {
public:
    MainWindow() : m_settings(QStringLiteral("PrismWrite"), QStringLiteral("Zhixu")), m_client(new zhixu::ChatCompletionClient(this)) {
        setWindowTitle(QStringLiteral("知序 · 学术写作工作台"));
        setMinimumSize(1180, 760);
        resize(1440, 900);
        loadPreferences();
        buildShell();
        connect(m_client, &zhixu::ChatCompletionClient::completed, this, [this](const QString &text) {
            if (m_testingApi) {
                m_testingApi = false;
                QMessageBox::information(this, QStringLiteral("连接成功"), QStringLiteral("模型服务已返回响应。"));
                return;
            }
            m_output->setPlainText(text);
            m_rewriteButton->setEnabled(true);
            m_rewriteButton->setText(QStringLiteral("开始润色"));
            statusBar()->showMessage(QStringLiteral("润色完成。请核对事实、数据与引文。"), 6000);
            QJsonObject entry;
            entry.insert(QStringLiteral("input"), m_source->toPlainText());
            entry.insert(QStringLiteral("output"), text);
            entry.insert(QStringLiteral("time"), QDateTime::currentDateTime().toString(Qt::ISODate));
            m_history.prepend(entry);
            saveHistory();
        });
        connect(m_client, &zhixu::ChatCompletionClient::failed, this, [this](const QString &message) {
            m_testingApi = false;
            m_rewriteButton->setEnabled(true);
            m_rewriteButton->setText(QStringLiteral("开始润色"));
            QMessageBox::warning(this, QStringLiteral("请求失败"), message + QStringLiteral("\n\n请检查端点、模型、鉴权信息及服务商的 API 兼容说明。"));
        });
    }

    void openPageForSmokeTest(int index) { setPage(qBound(0, index, 6)); }

private:
    QSettings m_settings;
    zhixu::ChatCompletionClient *m_client;
    QStackedWidget *m_pages = nullptr;
    QTextEdit *m_source = nullptr;
    QTextEdit *m_output = nullptr;
    QPushButton *m_rewriteButton = nullptr;
    QLineEdit *m_endpoint = nullptr;
    QLineEdit *m_model = nullptr;
    QLineEdit *m_apiKeyField = nullptr;
    QLineEdit *m_headers = nullptr;
    QTextEdit *m_template = nullptr;
    QLineEdit *m_responsePath = nullptr;
    QTextEdit *m_systemPrompt = nullptr;
    QTextEdit *m_voiceSample = nullptr;
    QCheckBox *m_useVoiceSample = nullptr;
    QComboBox *m_protocol = nullptr;
    QString m_apiKey;
    QStringList m_documents;
    QJsonArray m_history;
    QJsonObject m_documentBodies;
    QStringList m_pageNames{QStringLiteral("总览"), QStringLiteral("写作润色"), QStringLiteral("我的文档"), QStringLiteral("处理记录"), QStringLiteral("模型与 API"), QStringLiteral("设置"), QStringLiteral("帮助中心")};
    QList<QPushButton *> m_navButtons;
    bool m_testingApi = false;

    void loadPreferences() {
        m_apiKey = QString(); // Deliberately memory-only: never write the API secret into plain QSettings.
        m_documents = m_settings.value(QStringLiteral("documents"), QStringList{
            QStringLiteral("数字人文研究方法综述"), QStringLiteral("人工智能与高等教育"), QStringLiteral("研究计划：混合式学习")}).toStringList();
        const auto historyDoc = QJsonDocument::fromJson(m_settings.value(QStringLiteral("history")).toByteArray());
        if (historyDoc.isArray()) m_history = historyDoc.array();
        const auto bodyDoc = QJsonDocument::fromJson(m_settings.value(QStringLiteral("documentBodies")).toByteArray());
        if (bodyDoc.isObject()) m_documentBodies = bodyDoc.object();
    }

    void buildShell() {
        auto *central = new QWidget;
        central->setObjectName(QStringLiteral("root"));
        auto *layout = new QHBoxLayout(central);
        layout->setContentsMargins(0,0,0,0); layout->setSpacing(0);
        layout->addWidget(buildSidebar());

        auto *center = new QWidget;
        center->setObjectName(QStringLiteral("workspace"));
        auto *centerLayout = new QVBoxLayout(center);
        centerLayout->setContentsMargins(0,0,0,0); centerLayout->setSpacing(0);
        auto *topbar = new QWidget; topbar->setObjectName(QStringLiteral("topbar"));
        auto *topLayout = new QHBoxLayout(topbar); topLayout->setContentsMargins(26,0,26,0);
        m_breadcrumb = label(QStringLiteral("工作区   /   总览"), QStringLiteral("crumb"));
        topLayout->addWidget(m_breadcrumb); topLayout->addStretch();
        topLayout->addWidget(label(QStringLiteral("●  自动保存已开启"), QStringLiteral("saved")));
        auto *avatar = label(QStringLiteral("林"), QStringLiteral("avatar")); avatar->setAlignment(Qt::AlignCenter); topLayout->addWidget(avatar);
        centerLayout->addWidget(topbar);
        m_pages = new QStackedWidget;
        m_pages->addWidget(buildOverviewPage());
        m_pages->addWidget(buildEditorPage());
        m_pages->addWidget(buildDocumentsPage());
        m_pages->addWidget(buildHistoryPage());
        m_pages->addWidget(buildProviderPage());
        m_pages->addWidget(buildSettingsPage());
        m_pages->addWidget(buildHelpPage());
        centerLayout->addWidget(m_pages, 1);
        auto *footer = new QWidget; footer->setObjectName(QStringLiteral("footer"));
        auto *footerLayout = new QHBoxLayout(footer); footerLayout->setContentsMargins(26,10,26,10);
        footerLayout->addWidget(label(QStringLiteral("知序 · 专注于更好的学术表达")));
        footerLayout->addStretch(); footerLayout->addWidget(label(QStringLiteral("你的内容仅发送至自己配置的模型服务")));
        centerLayout->addWidget(footer);
        layout->addWidget(center,1);
        layout->addWidget(buildRightRail());
        setCentralWidget(central);
        setStatusBar(new QStatusBar);
        setStyleSheet(theme());
        setPage(0);
    }

    QWidget *buildSidebar() {
        auto *side = new QWidget; side->setObjectName(QStringLiteral("sidebar")); side->setFixedWidth(218);
        auto *v = new QVBoxLayout(side); v->setContentsMargins(16,22,16,16); v->setSpacing(8);
        auto *brandRow = new QHBoxLayout;
        auto *mark = label(QStringLiteral("知"), QStringLiteral("brandMark")); mark->setAlignment(Qt::AlignCenter); brandRow->addWidget(mark);
        auto *brandText = new QVBoxLayout; brandText->addWidget(label(QStringLiteral("知序"), QStringLiteral("brandName"))); brandText->addWidget(label(QStringLiteral("ACADEMIC STUDIO"), QStringLiteral("brandSub"))); brandRow->addLayout(brandText); brandRow->addStretch(); v->addLayout(brandRow);
        auto *profile = card(); auto *profileLayout = new QHBoxLayout(profile); profileLayout->setContentsMargins(10,9,10,9);
        auto *userIcon = label(QStringLiteral("林"), QStringLiteral("tinyAvatar")); userIcon->setAlignment(Qt::AlignCenter); profileLayout->addWidget(userIcon);
        auto *userInfo = new QVBoxLayout; userInfo->addWidget(label(QStringLiteral("林同学"),QStringLiteral("smallStrong"))); userInfo->addWidget(label(QStringLiteral("个人工作区"),QStringLiteral("mutedSmall"))); profileLayout->addLayout(userInfo); profileLayout->addStretch(); profileLayout->addWidget(label(QStringLiteral("v"),QStringLiteral("mutedSmall"))); v->addSpacing(12); v->addWidget(profile);
        auto *search = new QLineEdit; search->setPlaceholderText(QStringLiteral("搜索文档…")); search->setObjectName(QStringLiteral("search")); v->addWidget(search); v->addSpacing(8);
        v->addWidget(label(QStringLiteral("工  作  台"),QStringLiteral("navLabel")));
        const QStringList names{QStringLiteral("总览"),QStringLiteral("写作润色"),QStringLiteral("我的文档"),QStringLiteral("处理记录"),QStringLiteral("模型与 API"),QStringLiteral("设置"),QStringLiteral("帮助中心")};
        for (int i=0;i<names.size();++i) {
            if (i==4) { v->addSpacing(20); v->addWidget(label(QStringLiteral("偏好设置"),QStringLiteral("navLabel"))); }
            auto *b = new QPushButton(names[i]); b->setObjectName(QStringLiteral("navButton")); b->setCheckable(true); b->setCursor(Qt::PointingHandCursor); b->setMinimumHeight(36);
            connect(b,&QPushButton::clicked,this,[this,i]{setPage(i);}); m_navButtons.append(b); v->addWidget(b);
        }
        connect(search,&QLineEdit::textChanged,this,[this](const QString &q){ if(!q.isEmpty()) setPage(2); });
        v->addStretch();
        auto *plan = card(); auto *planLayout = new QVBoxLayout(plan); planLayout->setContentsMargins(11,11,11,11);
        planLayout->addWidget(label(QStringLiteral("•  写作空间"),QStringLiteral("smallStrong")));
        planLayout->addWidget(label(QStringLiteral("每个清晰的想法，都值得被好好表达。"),QStringLiteral("mutedSmall")));
        auto *start = button(QStringLiteral("开始写作  ↗"),true); connect(start,&QPushButton::clicked,this,[this]{setPage(1);}); planLayout->addWidget(start); v->addWidget(plan);
        v->addWidget(label(QStringLiteral("•  知序写作助手"),QStringLiteral("sidebarFoot")));
        return side;
    }

    QWidget *buildRightRail() {
        auto *rail = new QWidget; rail->setObjectName(QStringLiteral("rail")); rail->setFixedWidth(260);
        auto *v = new QVBoxLayout(rail); v->setContentsMargins(18,24,18,18); v->setSpacing(12);
        v->addWidget(label(QStringLiteral("动态"),QStringLiteral("sectionTitle")));
        v->addWidget(label(QStringLiteral("工作区的最新进展"),QStringLiteral("mutedSmall")));
        addActivity(v,QStringLiteral("+"),QStringLiteral("欢迎来到知序"),QStringLiteral("开始你的第一次润色之旅"));
        addActivity(v,QStringLiteral("A"),QStringLiteral("API 密钥由你保管"),QStringLiteral("关闭应用后，内存中的密钥即清除"));
        addActivity(v,QStringLiteral("↗"),QStringLiteral("留住你的表达"),QStringLiteral("保留观点、术语与引用格式"));
        auto *line = new QFrame; line->setFrameShape(QFrame::HLine); line->setObjectName(QStringLiteral("divider")); v->addSpacing(8); v->addWidget(line); v->addSpacing(6);
        v->addWidget(label(QStringLiteral("快速开始"),QStringLiteral("sectionTitle")));
        addQuick(v,QStringLiteral("01"),QStringLiteral("连接你的 AI"),QStringLiteral("兼容常见 JSON API"),4);
        addQuick(v,QStringLiteral("02"),QStringLiteral("粘贴一段草稿"),QStringLiteral("用自己的声音清晰表达"),1);
        addQuick(v,QStringLiteral("03"),QStringLiteral("保存写作成果"),QStringLiteral("保存在本地工作区"),2);
        v->addStretch();
        auto *note=card(); auto *nv=new QVBoxLayout(note); nv->setContentsMargins(11,11,11,11); nv->addWidget(label(QStringLiteral("!  保持学术诚信"),QStringLiteral("smallStrong"))); nv->addWidget(label(QStringLiteral("润色用于表达编辑。请核对事实和引文，并遵守所在机构的 AI 使用规范。"),QStringLiteral("mutedSmall"))); v->addWidget(note);
        v->addWidget(label(QStringLiteral("●  桌面端 · v0.1.0"),QStringLiteral("mutedSmall")));
        return rail;
    }

    void addActivity(QVBoxLayout *layout,const QString &icon,const QString &title,const QString &detail) {
        auto *row = new QWidget; auto *h = new QHBoxLayout(row); h->setContentsMargins(0,7,0,7); h->setSpacing(9);
        auto *badge=label(icon,QStringLiteral("activityIcon")); badge->setAlignment(Qt::AlignCenter); h->addWidget(badge);
        auto *texts=new QVBoxLayout; texts->setSpacing(3); texts->addWidget(label(title,QStringLiteral("smallStrong"))); texts->addWidget(label(detail,QStringLiteral("mutedSmall"))); h->addLayout(texts,1); layout->addWidget(row);
    }
    void addQuick(QVBoxLayout *layout,const QString &number,const QString &title,const QString &desc,int page) {
        auto *b=new QPushButton(number+QStringLiteral("   ")+title+QStringLiteral("\n       ")+desc); b->setObjectName(QStringLiteral("quickButton")); b->setCursor(Qt::PointingHandCursor); b->setMinimumHeight(52); connect(b,&QPushButton::clicked,this,[this,page]{setPage(page);}); layout->addWidget(b);
    }

    QWidget *pageFrame(const QString &eyebrow,const QString &title,const QString &description,QPushButton **action=nullptr) {
        auto *page=new QWidget; auto *outer=new QVBoxLayout(page); outer->setContentsMargins(26,23,26,20); outer->setSpacing(15);
        auto *row=new QHBoxLayout; auto *textCol=new QVBoxLayout; textCol->setSpacing(4);
        textCol->addWidget(label(eyebrow.toUpper(),QStringLiteral("eyebrow"))); textCol->addWidget(label(title,QStringLiteral("pageTitle"))); textCol->addWidget(label(description,QStringLiteral("pageDescription"))); row->addLayout(textCol); row->addStretch();
        if(action){*action=button(QStringLiteral("＋  开始润色"),true); row->addWidget(*action);}
        outer->addLayout(row); return page;
    }

    QWidget *buildOverviewPage() {
        QPushButton *start=nullptr; auto *page=pageFrame(QStringLiteral("YOUR WRITING SPACE"),QStringLiteral("早上好，林同学  ·"),QStringLiteral("从清晰的想法开始，让表达更贴近你的声音。"),&start); connect(start,&QPushButton::clicked,this,[this]{setPage(1);});
        auto *outer=qobject_cast<QVBoxLayout*>(page->layout());
        auto *metrics=new QHBoxLayout; metrics->setSpacing(10);
        addMetric(metrics,QStringLiteral("本周润色"),QStringLiteral("12 篇"),QStringLiteral("↗ 4 篇 较上周"));
        addMetric(metrics,QStringLiteral("累计处理字数"),QStringLiteral("28.6k"),QStringLiteral("循序渐进，保持节奏"));
        addMetric(metrics,QStringLiteral("我的文档"),QString::number(m_documents.size()),QStringLiteral("草稿与已保存内容"));
        addMetric(metrics,QStringLiteral("当前模型"),m_settings.value(QStringLiteral("model"),QStringLiteral("尚未配置")).toString(),QStringLiteral("模型由你选择"));
        outer->addLayout(metrics);
        auto *split=new QHBoxLayout; split->setSpacing(12);
        auto *left=new QVBoxLayout; left->setSpacing(12);
        auto *chart=card(); auto *cv=new QVBoxLayout(chart); cv->setContentsMargins(15,13,15,11); cv->addWidget(label(QStringLiteral("写作节奏"),QStringLiteral("cardTitle"))); cv->addWidget(label(QStringLiteral("近 7 天的润色活动"),QStringLiteral("mutedSmall"))); cv->addWidget(new ActivityChart); left->addWidget(chart,2);
        auto *recent=card(); auto *rv=new QVBoxLayout(recent); rv->setContentsMargins(15,13,15,12); rv->addWidget(label(QStringLiteral("最近文档"),QStringLiteral("cardTitle")));
        const int n=qMin(3,m_documents.size());
        for(int i=0;i<n;++i){auto *r=new QHBoxLayout; r->addWidget(label(QStringLiteral("•  ")+m_documents[i],QStringLiteral("docRow")),1); r->addWidget(label(QStringLiteral("已保存"),QStringLiteral("pill")));rv->addLayout(r);}
        auto *all=button(QStringLiteral("查看全部文档  ↗"));connect(all,&QPushButton::clicked,this,[this]{setPage(2);});rv->addWidget(all);left->addWidget(recent,1);
        split->addLayout(left,2);
        auto *right=new QVBoxLayout; right->setSpacing(12);
        auto *callout=card(); callout->setObjectName(QStringLiteral("callout")); auto *cl=new QVBoxLayout(callout);cl->setContentsMargins(16,15,16,15);cl->addWidget(label(QStringLiteral("•  WRITE WITH CLARITY"),QStringLiteral("eyebrow")));cl->addWidget(label(QStringLiteral("让好想法，更好表达。"),QStringLiteral("calloutTitle")));cl->addWidget(label(QStringLiteral("优化句式与段落衔接，同时保留你的观点、术语和引用。"),QStringLiteral("mutedSmall")));auto *go=button(QStringLiteral("打开写作空间  ↗"),true);connect(go,&QPushButton::clicked,this,[this]{setPage(1);});cl->addWidget(go);right->addWidget(callout,2);
        auto *quote=card();auto *ql=new QVBoxLayout(quote);ql->setContentsMargins(15,13,15,13);ql->addWidget(label(QStringLiteral("“清晰的表达不是装饰，而是思想的一部分。”"),QStringLiteral("quote")));ql->addWidget(label(QStringLiteral("写作小记 · 让读者看见你的思路"),QStringLiteral("mutedSmall")));right->addWidget(quote,1);
        split->addLayout(right,1);outer->addLayout(split,1);return page;
    }

    void addMetric(QHBoxLayout *layout,const QString &name,const QString &value,const QString &note) {
        auto *frame=card();auto *v=new QVBoxLayout(frame);v->setContentsMargins(13,12,13,12);v->setSpacing(5);v->addWidget(label(name,QStringLiteral("mutedSmall")));v->addWidget(label(value,QStringLiteral("metricValue")));v->addWidget(label(note,QStringLiteral("metricNote")));layout->addWidget(frame,1);
    }

    QWidget *buildEditorPage() {
        auto *page=pageFrame(QStringLiteral("THE WRITING DESK"),QStringLiteral("写作润色"),QStringLiteral("让表达更自然、清晰；观点和学术责任始终属于你。"));
        auto *outer=qobject_cast<QVBoxLayout*>(page->layout()); auto *split=new QHBoxLayout; split->setSpacing(12);
        auto *editors=new QVBoxLayout; editors->setSpacing(10);
        auto *sourceCard=card();auto *sv=new QVBoxLayout(sourceCard);sv->setContentsMargins(13,12,13,12);auto *sh=new QHBoxLayout;sh->addWidget(label(QStringLiteral("原文草稿"),QStringLiteral("cardTitle")));sh->addStretch();auto *sample=button(QStringLiteral("载入示例"));sh->addWidget(sample);sv->addLayout(sh);
        m_source=new QTextEdit;m_source->setPlaceholderText(QStringLiteral("粘贴或输入论文段落…\n\n建议一次处理 1–3 个自然段，并保留引用标记。"));sv->addWidget(m_source,1);auto *sourceInfo=label(QStringLiteral("内容仅在本地编辑，提交后发送至你配置的模型服务。"),QStringLiteral("mutedSmall"));sv->addWidget(sourceInfo);connect(sample,&QPushButton::clicked,this,[this]{m_source->setPlainText(QStringLiteral("随着数字技术的持续发展，人工智能逐渐应用于教育领域。本文关注人工智能技术对高等教育教学模式的影响，并分析其中的机遇与挑战。分析结果表明，人工智能能够通过个性化学习路径提升学习效率，同时也引发了关于数据隐私与学术诚信的讨论。"));});editors->addWidget(sourceCard,1);
        auto *outputCard=card();auto *ov=new QVBoxLayout(outputCard);ov->setContentsMargins(13,12,13,12);ov->addWidget(label(QStringLiteral("润色结果"),QStringLiteral("cardTitle")));m_output=new QTextEdit;m_output->setReadOnly(true);m_output->setPlaceholderText(QStringLiteral("结果会显示在这里。请仔细核对事实、数据和引用。"));ov->addWidget(m_output,1);auto *outputActions=new QHBoxLayout;auto *copy=button(QStringLiteral("复制结果"));auto *save=button(QStringLiteral("保存到文档"));outputActions->addWidget(copy);outputActions->addWidget(save);outputActions->addStretch();ov->addLayout(outputActions);connect(copy,&QPushButton::clicked,this,[this]{QApplication::clipboard()->setText(m_output->toPlainText());statusBar()->showMessage(QStringLiteral("已复制到剪贴板"),2500);});connect(save,&QPushButton::clicked,this,[this]{saveDocument();});editors->addWidget(outputCard,1);
        split->addLayout(editors,3);
        auto *settingsCard=card();settingsCard->setMinimumWidth(210);settingsCard->setMaximumWidth(260);auto *settingsLayout=new QVBoxLayout(settingsCard);settingsLayout->setContentsMargins(13,13,13,13);settingsLayout->addWidget(label(QStringLiteral("润色设置"),QStringLiteral("cardTitle")));
        settingsLayout->addWidget(label(QStringLiteral("写作风格"),QStringLiteral("fieldLabel")));auto *style=new QComboBox;style->addItems({QStringLiteral("自然清晰"),QStringLiteral("严谨学术"),QStringLiteral("简洁凝练")});settingsLayout->addWidget(style);
        settingsLayout->addWidget(label(QStringLiteral("修改幅度"),QStringLiteral("fieldLabel")));auto *intensity=new QComboBox;intensity->addItems({QStringLiteral("轻度校订 · 尽量保留原句"),QStringLiteral("适度润色 · 平衡清晰度"),QStringLiteral("结构调整 · 保留核心观点")});settingsLayout->addWidget(intensity);
        settingsLayout->addWidget(label(QStringLiteral("输出语言"),QStringLiteral("fieldLabel")));auto *language=new QComboBox;language->addItems({QStringLiteral("与原文一致"),QStringLiteral("简体中文"),QStringLiteral("English")});settingsLayout->addWidget(language);
        settingsLayout->addWidget(label(QStringLiteral("补充要求（选填）"),QStringLiteral("fieldLabel")));auto *extra=new QTextEdit;extra->setMaximumHeight(65);extra->setPlaceholderText(QStringLiteral("例如：保留第一人称"));settingsLayout->addWidget(extra);
        settingsLayout->addWidget(label(QStringLiteral("我的表达样本"),QStringLiteral("fieldLabel")));m_voiceSample=new QTextEdit;m_voiceSample->setMaximumHeight(88);m_voiceSample->setPlaceholderText(QStringLiteral("可选：粘贴你自己写过的一小段文字，帮助模型理解你的语气与句式偏好。"));m_voiceSample->setPlainText(m_settings.value(QStringLiteral("voiceSample")).toString());settingsLayout->addWidget(m_voiceSample);
        m_useVoiceSample=new QCheckBox(QStringLiteral("本次使用样本（随请求发送）"));m_useVoiceSample->setChecked(false);settingsLayout->addWidget(m_useVoiceSample);connect(m_voiceSample,&QTextEdit::textChanged,this,[this]{m_settings.setValue(QStringLiteral("voiceSample"),m_voiceSample->toPlainText());});
        m_rewriteButton=button(QStringLiteral("开始润色"),true);settingsLayout->addWidget(m_rewriteButton);connect(m_rewriteButton,&QPushButton::clicked,this,[this,style,language,extra,intensity]{runRewrite(style->currentText(),language->currentText(),extra->toPlainText(),intensity->currentText());});
        auto *hint=label(QStringLiteral("当前模型：")+m_settings.value(QStringLiteral("model"),QStringLiteral("未配置")).toString(),QStringLiteral("mutedSmall"));settingsLayout->addWidget(hint);auto *settingsLink=button(QStringLiteral("配置模型 API  ↗"));connect(settingsLink,&QPushButton::clicked,this,[this]{setPage(4);});settingsLayout->addWidget(settingsLink);settingsLayout->addStretch();settingsLayout->addWidget(label(QStringLiteral("润色不会替代研究与判断。请遵循所在机构的 AI 使用规范。"),QStringLiteral("mutedSmall")));
        split->addWidget(settingsCard);outer->addLayout(split,1);return page;
    }

    void runRewrite(const QString &style,const QString &language,const QString &extra,const QString &intensity=QStringLiteral("适度润色 · 平衡清晰度")) {
        const QString source=m_source->toPlainText().trimmed();if(source.isEmpty()){QMessageBox::information(this,QStringLiteral("还没有草稿"),QStringLiteral("请先输入或粘贴一段论文草稿。"));return;}
        if(m_apiKey.isEmpty()){
            QString demo=source;demo.replace(QStringLiteral("随着数字技术的快速发展"),QStringLiteral("在数字技术持续演进的背景下"));demo.replace(QStringLiteral("得到了广泛应用"),QStringLiteral("逐渐应用于多个场景"));demo.replace(QStringLiteral("本文旨在探讨"),QStringLiteral("本文关注"));demo.replace(QStringLiteral("研究发现"),QStringLiteral("分析结果表明"));
            m_output->setPlainText(demo);statusBar()->showMessage(QStringLiteral("演示模式：连接自己的模型 API 以获取真实润色结果。"),5000);return;
        }
        zhixu::ChatCompletionConfig config;config.endpoint=QUrl(m_endpoint->text().trimmed());config.model=m_model->text().trimmed();config.apiKey=m_apiKey;config.customJson=(m_protocol->currentIndex()==1);config.responsePath=m_responsePath->text().trimmed();config.requestTemplate=m_template->toPlainText();
        bool ok=false;config.extraHeaders=QJsonDocument::fromJson(m_headers->text().toUtf8(),nullptr).object();if(!m_headers->text().trimmed().isEmpty()){QJsonParseError err;QJsonDocument::fromJson(m_headers->text().toUtf8(),&err);if(err.error!=QJsonParseError::NoError){QMessageBox::warning(this,QStringLiteral("请求头格式错误"),QStringLiteral("额外请求头必须是有效 JSON 对象。"));return;}}
        config.temperature=m_settings.value(QStringLiteral("temperature"),0.65).toDouble(&ok);if(!ok)config.temperature=0.65;
        const QString basePrompt=m_systemPrompt->toPlainText().trimmed();QString system=(basePrompt.isEmpty()?QStringLiteral("你是一位严谨的学术写作编辑。请在不改变原文观点、事实、数据与引用的前提下，优化表达的清晰度、自然度和逻辑衔接。避免新增未经证实的内容；保留作者的用词选择、专业术语和文献标记，不要为改写而改写。只返回润色后的正文。"):basePrompt)+QStringLiteral("\n写作风格：%1。输出语言：%2。修改幅度：%3。补充要求：%4").arg(style,language,intensity,extra);if(m_useVoiceSample&&m_useVoiceSample->isChecked()&&m_voiceSample&&!m_voiceSample->toPlainText().trimmed().isEmpty())system+=QStringLiteral("\n以下是作者本人提供的写作样本，仅用于参考其语气、句式偏好和表达节奏；不要复用样本中的论点、事实或原句。\n--- 写作样本开始 ---\n%1\n--- 写作样本结束 ---").arg(m_voiceSample->toPlainText().trimmed());
        m_rewriteButton->setEnabled(false);m_rewriteButton->setText(QStringLiteral("正在润色…"));statusBar()->showMessage(QStringLiteral("正在请求你配置的模型…"));m_client->complete(config,system,source);
    }

    QWidget *buildDocumentsPage() {
        QPushButton *newDoc=nullptr;auto *page=pageFrame(QStringLiteral("YOUR LIBRARY"),QStringLiteral("我的文档"),QStringLiteral("整理草稿与润色成果。内容保存在这台电脑的用户配置中。"),&newDoc);connect(newDoc,&QPushButton::clicked,this,[this]{setPage(1);});
        auto *outer=qobject_cast<QVBoxLayout*>(page->layout());auto *panel=card();auto *v=new QVBoxLayout(panel);v->setContentsMargins(15,14,15,14);v->addWidget(label(QStringLiteral("全部文档 · 最近编辑"),QStringLiteral("cardTitle")));
        for(const auto &doc:m_documents){auto *row=new QHBoxLayout;row->addWidget(label(QStringLiteral("•  ")+doc,QStringLiteral("docRow")),1);row->addWidget(label(QStringLiteral("本地"),QStringLiteral("pill")));auto *open=button(QStringLiteral("打开"));connect(open,&QPushButton::clicked,this,[this,doc]{const QString body=m_documentBodies.value(doc).toString();if(body.isEmpty()){QMessageBox::information(this,QStringLiteral("示例文档"),QStringLiteral("这是初始示例条目。润色并保存后，正文会在此处可打开。"));return;}m_source->setPlainText(body);m_output->clear();setPage(1);});row->addWidget(open);v->addLayout(row);auto *line=new QFrame;line->setFrameShape(QFrame::HLine);line->setObjectName(QStringLiteral("divider"));v->addWidget(line);}
        v->addStretch();outer->addWidget(panel,1);return page;
    }
    QWidget *buildHistoryPage() {
        auto *page=pageFrame(QStringLiteral("YOUR VERSIONS"),QStringLiteral("处理记录"),QStringLiteral("回顾这台电脑上的润色记录。"));auto *outer=qobject_cast<QVBoxLayout*>(page->layout());auto *panel=card();auto *v=new QVBoxLayout(panel);v->setContentsMargins(15,14,15,14);v->addWidget(label(QStringLiteral("最近活动"),QStringLiteral("cardTitle")));
        if(m_history.isEmpty())v->addWidget(label(QStringLiteral("完成润色后，记录会出现在这里。"),QStringLiteral("mutedSmall")));
        else for(const auto &entry:m_history){auto obj=entry.toObject();v->addWidget(label(QStringLiteral("•  ")+obj.value(QStringLiteral("time")).toString(),QStringLiteral("smallStrong")));v->addWidget(label(obj.value(QStringLiteral("input")).toString().left(90),QStringLiteral("mutedSmall")));}
        auto *clear=button(QStringLiteral("清空记录"));connect(clear,&QPushButton::clicked,this,[this,v]{m_history={};saveHistory();setPage(3);});v->addWidget(clear);v->addStretch();outer->addWidget(panel,1);return page;
    }

    QWidget *buildProviderPage() {
        auto *page=pageFrame(QStringLiteral("CONNECT YOUR MODEL"),QStringLiteral("模型与 API"),QStringLiteral("配置兼容 OpenAI 格式的 API，或用自定义 JSON 模板连接其他 HTTP JSON 服务。"));
        auto *scroll=new QScrollArea;scroll->setWidgetResizable(true);scroll->setFrameShape(QFrame::NoFrame);auto *content=new QWidget;auto *v=new QVBoxLayout(content);v->setContentsMargins(0,0,4,0);v->setSpacing(12);
        auto *panel=card();auto *form=new QVBoxLayout(panel);form->setContentsMargins(15,14,15,14);form->setSpacing(7);form->addWidget(label(QStringLiteral("自定义服务连接"),QStringLiteral("cardTitle")));
        m_protocol=new QComboBox;m_protocol->addItems({QStringLiteral("OpenAI Chat Completions 兼容"),QStringLiteral("自定义 JSON 请求 / 响应")});m_protocol->setCurrentIndex(m_settings.value(QStringLiteral("customJson"),false).toBool()?1:0);addField(form,QStringLiteral("请求协议"),m_protocol);
        m_endpoint=new QLineEdit(m_settings.value(QStringLiteral("endpoint"),QStringLiteral("https://api.openai.com/v1/chat/completions")).toString());m_endpoint->setPlaceholderText(QStringLiteral("https://api.example.com/..."));addField(form,QStringLiteral("完整 API 请求地址"),m_endpoint);
        m_model=new QLineEdit(m_settings.value(QStringLiteral("model"),QStringLiteral("gpt-4o-mini")).toString());addField(form,QStringLiteral("模型名称"),m_model);
        m_apiKeyField=new QLineEdit;m_apiKeyField->setEchoMode(QLineEdit::Password);m_apiKeyField->setPlaceholderText(QStringLiteral("本次运行内存使用，关闭应用即清除"));addField(form,QStringLiteral("API 密钥（仅内存保存）"),m_apiKeyField);
        m_headers=new QLineEdit(m_settings.value(QStringLiteral("headers"),QString()).toString());m_headers->setPlaceholderText(QStringLiteral("例如：{\"X-API-Key\":\"{{apiKey}}\"}"));addField(form,QStringLiteral("额外请求头 JSON（可选）"),m_headers);
        auto *temperature=new QLineEdit(QString::number(m_settings.value(QStringLiteral("temperature"),0.65).toDouble()));addField(form,QStringLiteral("Temperature"),temperature);
        m_template=new QTextEdit;m_template->setPlainText(m_settings.value(QStringLiteral("requestTemplate"),QStringLiteral("{\n  \"model\": {{model}},\n  \"messages\": [\n    { \"role\": \"system\", \"content\": {{system}} },\n    { \"role\": \"user\", \"content\": {{user}} }\n  ],\n  \"temperature\": {{temperature}}\n}")).toString());m_template->setMinimumHeight(150);addField(form,QStringLiteral("自定义 JSON 请求模板（占位符：{{model}} {{system}} {{user}} {{temperature}}）"),m_template);
        m_responsePath=new QLineEdit(m_settings.value(QStringLiteral("responsePath"),QStringLiteral("choices.0.message.content")).toString());addField(form,QStringLiteral("响应文本路径（点号分隔，数组从 0 开始）"),m_responsePath);
        auto *system=new QTextEdit;system->setPlainText(m_settings.value(QStringLiteral("systemPrompt"),QStringLiteral("你是一位严谨的学术写作编辑。请在不改变原文观点、事实、数据与引用的前提下，优化表达的清晰度、自然度和逻辑衔接。避免新增未经证实的内容；只返回润色后的正文。")).toString());system->setMinimumHeight(90);addField(form,QStringLiteral("系统提示词"),system);m_systemPrompt=system;
        auto *secretNote=label(QStringLiteral("密钥默认不写入设置文件，仅保留在当前运行内存。自定义鉴权可在请求头 JSON 中使用 {{apiKey}}。网络请求由本桌面端直接发往 API 服务。"),QStringLiteral("mutedSmall"));form->addWidget(secretNote);
        auto *actions=new QHBoxLayout;auto *save=button(QStringLiteral("保存配置"),true);auto *test=button(QStringLiteral("测试连接"));actions->addWidget(save);actions->addWidget(test);actions->addStretch();form->addLayout(actions);
        connect(m_protocol,qOverload<int>(&QComboBox::currentIndexChanged),this,[this](int index){m_template->setVisible(index==1);m_responsePath->setVisible(index==1);});
        m_template->setVisible(m_protocol->currentIndex()==1);m_responsePath->setVisible(m_protocol->currentIndex()==1);
        connect(save,&QPushButton::clicked,this,[this,temperature]{saveProvider(temperature);QMessageBox::information(this,QStringLiteral("已保存"),QStringLiteral("服务设置已保存。API 密钥不会写入磁盘。"));});
        connect(test,&QPushButton::clicked,this,[this,temperature]{saveProvider(temperature);if(m_apiKey.isEmpty()){QMessageBox::information(this,QStringLiteral("需要 API 密钥"),QStringLiteral("请先输入密钥，再测试连接。密钥仅保留在当前程序运行期间。"));return;}zhixu::ChatCompletionConfig config;config.endpoint=QUrl(m_endpoint->text().trimmed());config.model=m_model->text().trimmed();config.apiKey=m_apiKey;config.customJson=(m_protocol->currentIndex()==1);config.requestTemplate=m_template->toPlainText();config.responsePath=m_responsePath->text().trimmed();QJsonParseError err;const auto headerDoc=QJsonDocument::fromJson(m_headers->text().toUtf8(),&err);if(!m_headers->text().trimmed().isEmpty()&&err.error!=QJsonParseError::NoError){QMessageBox::warning(this,QStringLiteral("请求头格式错误"),QStringLiteral("额外请求头必须是有效 JSON 对象。"));return;}config.extraHeaders=headerDoc.object();config.temperature=temperature->text().toDouble();m_testingApi=true;m_client->complete(config,QStringLiteral("仅返回连接成功四个字。"),QStringLiteral("连接成功"));});
        v->addWidget(panel);auto *note=card();auto *nv=new QVBoxLayout(note);nv->setContentsMargins(15,13,15,13);nv->addWidget(label(QStringLiteral("接口兼容说明"),QStringLiteral("cardTitle")));nv->addWidget(label(QStringLiteral("可映射大多数 JSON 请求/响应 API。流式输出、OAuth、多步骤签名等专有协议需单独适配。请确认服务条款、费用、数据留存和隐私政策。"),QStringLiteral("mutedSmall")));v->addWidget(note);scroll->setWidget(content);
        auto *outer=qobject_cast<QVBoxLayout*>(page->layout());outer->addWidget(scroll,1);return page;
    }

    void addField(QVBoxLayout *layout,const QString &title,QWidget *field){layout->addWidget(label(title,QStringLiteral("fieldLabel")));layout->addWidget(field);}
    void saveProvider(QLineEdit *temperature){
        m_apiKey=m_apiKeyField->text().trimmed();m_settings.setValue(QStringLiteral("endpoint"),m_endpoint->text().trimmed());m_settings.setValue(QStringLiteral("model"),m_model->text().trimmed());m_settings.setValue(QStringLiteral("headers"),m_headers->text().trimmed());m_settings.setValue(QStringLiteral("temperature"),temperature->text().toDouble());m_settings.setValue(QStringLiteral("customJson"),m_protocol->currentIndex()==1);m_settings.setValue(QStringLiteral("requestTemplate"),m_template->toPlainText());m_settings.setValue(QStringLiteral("responsePath"),m_responsePath->text().trimmed());m_settings.setValue(QStringLiteral("systemPrompt"),m_systemPrompt->toPlainText());
    }
    void saveDocument(){const QString text=m_output->toPlainText().trimmed();if(text.isEmpty()){QMessageBox::information(this,QStringLiteral("没有结果"),QStringLiteral("完成润色后再保存。"));return;}const QString title=text.left(30).replace('\n',' ');m_documents.prepend(title);m_documents.removeDuplicates();m_documentBodies.insert(title,text);m_settings.setValue(QStringLiteral("documents"),m_documents);m_settings.setValue(QStringLiteral("documentBodies"),QJsonDocument(m_documentBodies).toJson(QJsonDocument::Compact));QMessageBox::information(this,QStringLiteral("已保存"),QStringLiteral("结果已保存到本地文档列表。"));}
    void saveHistory(){m_settings.setValue(QStringLiteral("history"),QJsonDocument(m_history).toJson(QJsonDocument::Compact));}

    QWidget *buildSettingsPage(){auto *page=pageFrame(QStringLiteral("PREFERENCES"),QStringLiteral("设置"),QStringLiteral("桌面数据保存在当前用户配置中。"));auto *outer=qobject_cast<QVBoxLayout*>(page->layout());auto *panel=card();auto *v=new QVBoxLayout(panel);v->setContentsMargins(15,14,15,14);v->addWidget(label(QStringLiteral("本地数据与隐私"),QStringLiteral("cardTitle")));v->addWidget(label(QStringLiteral("你的论文草稿只会在点击润色时发送至配置的模型服务。知序不提供托管服务。API 密钥仅保留在本次程序运行的内存中，关闭应用后需重新输入。"),QStringLiteral("mutedSmall")));auto *exportButton=button(QStringLiteral("导出处理记录 JSON"));connect(exportButton,&QPushButton::clicked,this,[this]{const QString path=QFileDialog::getSaveFileName(this,QStringLiteral("导出记录"),QStringLiteral("zhixu-history.json"),QStringLiteral("JSON (*.json)"));if(path.isEmpty())return;QFile file(path);if(file.open(QIODevice::WriteOnly)){file.write(QJsonDocument(m_history).toJson(QJsonDocument::Indented));file.close();}});v->addWidget(exportButton);auto *clear=button(QStringLiteral("清空处理记录"));connect(clear,&QPushButton::clicked,this,[this]{if(QMessageBox::question(this,QStringLiteral("确认"),QStringLiteral("确定清除本地处理记录？"))==QMessageBox::Yes){m_history={};saveHistory();setPage(5);}});v->addWidget(clear);v->addStretch();outer->addWidget(panel,1);return page;}
    QWidget *buildHelpPage(){auto *page=pageFrame(QStringLiteral("A LITTLE HELP"),QStringLiteral("帮助中心"),QStringLiteral("知序帮助你表达清楚自己的研究，而不是替代研究本身。"));auto *outer=qobject_cast<QVBoxLayout*>(page->layout());auto *panel=card();auto *v=new QVBoxLayout(panel);v->setContentsMargins(15,14,15,14);const QStringList qas{QStringLiteral("如何连接 AI 服务？\n使用 OpenAI 兼容模式，或通过 JSON 模板映射其他非流式 HTTP JSON API。"),QStringLiteral("论文会发送到哪里？\n仅当你主动点击润色时，文本会从本机直接发往配置的服务商。请查看服务商的数据政策。"),QStringLiteral("怎样让表达不那么模板化？\n可选填自己的写作样本，让模型参考你的语气与句式；请只使用自己的文字，并检查润色稿是否仍忠实于原意。"),QStringLiteral("API 密钥保存在哪里？\n当前桌面版本只在程序运行期间保存在内存，不写入设置文件。" )};for(const auto &qa:qas)v->addWidget(label(qa,QStringLiteral("faq")));outer->addWidget(panel,1);return page;}

    QLabel *m_breadcrumb=nullptr;
    void setPage(int index){m_pages->setCurrentIndex(index);m_breadcrumb->setText(QStringLiteral("工作区   /   ")+m_pageNames[index]);for(int i=0;i<m_navButtons.size();++i){m_navButtons[i]->setProperty("active",i==index);m_navButtons[i]->style()->unpolish(m_navButtons[i]);m_navButtons[i]->style()->polish(m_navButtons[i]);}}

    QString theme() const {return QStringLiteral(R"(
        QWidget { background:#151719; color:#e8ece9; font-family:'Noto Sans CJK SC','Microsoft YaHei UI','Noto Sans SC',sans-serif; font-size:9pt; }
        QWidget#root { background:#151719; } QWidget#sidebar { background:#121416; border-right:1px solid #292e30; } QWidget#workspace { background:#151719; }
        QWidget#rail { background:#131517; border-left:1px solid #292e30; } QWidget#topbar { background:#151719; border-bottom:1px solid #292e30; }
        QWidget#footer { background:#151719; border-top:1px solid #292e30; } QFrame[card="true"] { background:#1b1f21; border:1px solid #2b3032; border-radius:8px; }
        QLabel#brandMark { background:#b5f66b; color:#192317; border-radius:8px; font-size:18pt; font-weight:bold; min-width:30px; max-width:30px; min-height:30px; max-height:30px; }
        QLabel#brandName { font-size:14pt; font-weight:700; letter-spacing:1px; } QLabel#brandSub { color:#7d8782; font-size:6pt; letter-spacing:2px; }
        QLabel#navLabel { color:#737d79; font-size:8pt; padding:5px 4px; } QPushButton#navButton { background:transparent; color:#929b97; text-align:left; padding:0 11px; border:0; border-radius:6px; font-size:9pt; }
        QPushButton#navButton:hover { background:#202425; color:#fff; } QPushButton#navButton[active="true"] { background:#b5f66b; color:#172015; font-weight:700; }
        QLabel#tinyAvatar,QLabel#avatar { background:#bfe994; color:#203321; border-radius:14px; min-width:27px; max-width:27px; min-height:27px; max-height:27px; font-weight:bold; }
        QLabel#avatar { background:#d7a7c8; } QLabel#smallStrong { color:#e6eae7; font-weight:600; font-size:9pt; } QLabel#mutedSmall { color:#858e89; font-size:8pt; }
        QLabel#sidebarFoot { color:#848d89; font-size:8pt; padding:12px 0 2px; } QLineEdit,QTextEdit,QComboBox { background:#131617; border:1px solid #343a3b; border-radius:5px; padding:8px; color:#e2e7e3; selection-background-color:#547a3d; }
        QLineEdit:focus,QTextEdit:focus,QComboBox:focus { border:1px solid #8fc957; } QLineEdit#search { min-height:20px; } QTextEdit { line-height:1.5; }
        QPushButton { background:#24292a; color:#dbe1dd; border:1px solid #363d3d; border-radius:5px; padding:6px 11px; }
        QPushButton:hover { background:#2c3331; } QPushButton:disabled { color:#67716c; background:#202425; }
        QPushButton[primary="true"] { background:#b5f66b; color:#182216; font-weight:700; border:0; } QPushButton[primary="true"]:hover { background:#c8ff8a; }
        QLabel#eyebrow { color:#a7e56b; font-size:8pt; letter-spacing:1.5px; } QLabel#pageTitle { font-size:19pt; font-weight:700; color:#f2f5f3; } QLabel#pageDescription { color:#89928d; font-size:9pt; }
        QLabel#crumb { color:#adb5b1; font-size:9pt; } QLabel#saved { color:#85908b; font-size:8pt; padding-right:12px; } QLabel#sectionTitle { font-weight:700; font-size:11pt; }
        QLabel#cardTitle { font-weight:700; font-size:10pt; color:#eff2ef; } QLabel#metricValue { font-size:20pt; font-weight:700; color:#f4f6f4; } QLabel#metricNote { color:#a4d878; font-size:8pt; }
        QLabel#docRow { color:#d4d9d5; border:0; padding:6px; } QLabel#pill { color:#b9ec82; background:#2b3527; border-radius:4px; padding:4px 7px; font-size:8pt; }
        QLabel#activityIcon { color:#b5f66b; background:#293629; border-radius:6px; min-width:23px; max-width:23px; min-height:23px; max-height:23px; }
        QCheckBox { color:#aab2ae; spacing:7px; font-size:8pt; } QCheckBox::indicator { width:14px; height:14px; border:1px solid #465044; border-radius:3px; background:#131617; } QCheckBox::indicator:checked { background:#b5f66b; border-color:#b5f66b; }
        QPushButton#quickButton { text-align:left; background:transparent; color:#dfe4e0; border:1px solid transparent; line-height:1.5; } QPushButton#quickButton:hover { background:#1b1f21; border-color:#303637; }
        QFrame#callout { background:#20291f; border-color:#364330; } QLabel#calloutTitle { font-size:16pt; font-weight:700; } QLabel#quote { color:#bdc5c0; font-size:10pt; }
        QLabel#fieldLabel { color:#aab2ae; font-size:8pt; padding-top:4px; } QLabel#faq { background:#1b1f21; border:1px solid #2b3032; border-radius:6px; padding:13px; color:#b5bdb8; }
        QFrame#divider { color:#2d3334; background:#2d3334; max-height:1px; border:0; } QStatusBar { background:#151719; color:#929b96; border-top:1px solid #292e30; }
        QScrollArea,QScrollArea>QWidget>QWidget { background:transparent; border:0; } QScrollBar:vertical { background:#171a1c; width:9px; } QScrollBar::handle:vertical { background:#3b4440; border-radius:4px; min-height:22px; }
    )");}
};

} // namespace

int main(int argc,char **argv){
    QApplication app(argc,argv);
    QApplication::setOrganizationName(QStringLiteral("PrismWrite"));
    QApplication::setApplicationName(QStringLiteral("Zhixu"));
    QCommandLineParser parser;parser.addHelpOption();
    QCommandLineOption screenshotOption(QStringList{QStringLiteral("screenshot")},QStringLiteral("Save a UI smoke-test screenshot and exit."),QStringLiteral("file"));
    QCommandLineOption pageOption(QStringList{QStringLiteral("page")},QStringLiteral("Page index for screenshot: 0 overview, 1 editor, 2 documents, 3 history, 4 API, 5 settings, 6 help."),QStringLiteral("index"));
    parser.addOption(screenshotOption);parser.addOption(pageOption);parser.process(app);
    MainWindow window;if(parser.isSet(pageOption))window.openPageForSmokeTest(parser.value(pageOption).toInt());window.show();
    if(parser.isSet(screenshotOption)){const QString path=parser.value(screenshotOption);QTimer::singleShot(800,&window,[&window,&app,path]{window.grab().save(path);app.quit();});}
    return app.exec();
}
