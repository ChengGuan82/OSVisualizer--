#pragma once
#include "ui/SimulationUi.h"
#include "ui/Charts.h"

namespace osvui {
inline const std::vector<osv::Process> cpuExample{
    {1, 0, 5, 2}, {2, 1, 3, 1}, {3, 2, 4, 3}, {4, 4, 2, 2}
};

// Inspect the state after all events at an integer time, including dispatch.
class SchedulePreview final : public QWidget {
    const osv::ScheduleResult trace_ = osv::StandardScheduler(osv::Scheduling::RR, 2).run(cpuExample);
    const std::vector<osv::CpuEvent> events_ = osv::cpuEvents(trace_, osv::Scheduling::RR);
    int time_ = 2;
    int end() const { return trace_.timeline.back().end; }
    double unit() const { return (width() - 100.) / end(); }
    void inspect(int time) {
        time_ = std::clamp(time, 0, end());
        update();
    }
public:
    int currentTime() const { return time_; }
    SchedulePreview() {
        setMinimumHeight(215);
        setMaximumHeight(340);
        setMouseTracking(true);
        setCursor(Qt::CrossCursor);
        setFocusPolicy(Qt::StrongFocus);
        setAccessibleName("时间片轮转示例，左右方向键查看各时刻的进程");
    }
protected:
    void mouseMoveEvent(QMouseEvent* event) override {
        inspect(qFloor((event->position().x() - 72) / unit()));
    }
    void keyPressEvent(QKeyEvent* event) override {
        if (event->key() == Qt::Key_Left) inspect(time_ - 1);
        else if (event->key() == Qt::Key_Right) inspect(time_ + 1);
        else QWidget::keyPressEvent(event);
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(rect(), QColor("#202225"));
        const double pitch = (height() - 87.) / cpuExample.size();
        auto x = [this](int time) { return 72. + time * unit(); };
        auto y = [pitch](int pid) { return 35. + pitch * (pid - .5); };
        auto e = std::find_if(events_.rbegin(), events_.rend(),
                              [this](const auto& value) { return value.time <= time_; });
        QFont mono("Consolas");
        mono.setPixelSize(14);
        p.setFont(mono);
        for (int t = 0; t <= end(); ++t) {
            p.setPen(QColor("#34373a"));
            p.drawLine(QPointF(x(t), 35), QPointF(x(t), height()-52));
            p.setPen(t == time_ ? QColor("#b3e6ce") : QColor("#a9abaf"));
            p.drawText(QRectF(x(t)-17, 9, 34, 20), Qt::AlignCenter, QString::number(t));
        }
        for (const auto& process : trace_.processes) {
            const int pid = process.pid;
            const int start = cpuExample.at(pid-1).arrival;
            p.setPen(QColor("#edece8"));
            p.drawText(QRectF(20, y(pid)-12, 38, 24), Qt::AlignCenter, QString("P%1").arg(pid));
            p.setPen(QPen(QColor("#777b7e"), 1.5, Qt::DashLine));
            p.drawLine(QPointF(x(start), y(pid)), QPointF(x(process.completion), y(pid)));
        }
        for (const auto& s : trace_.timeline) {
            const bool current = s.start <= time_ && time_ < s.end;
            QColor color = processColor(s.pid);
            if (!current) color = color.darker(135);
            p.setPen(Qt::NoPen);
            p.setBrush(color);
            p.drawRoundedRect(QRectF(x(s.start), y(s.pid)-10, x(s.end)-x(s.start), 20), 3, 3);
        }
        p.setPen(QPen(QColor("#b3e6ce"), 1.5));
        p.drawLine(QPointF(x(time_), 31), QPointF(x(time_), height()-52));
        p.setFont(font());
        p.setPen(QColor("#37393c"));
        p.drawLine(20, height()-43, width()-20, height()-43);
        p.setPen(QColor("#efefeb"));
        QString state = e->running < 0 ? "全部完成" : QString("P%1 运行中").arg(e->running);
        QString waiting = e->ready.empty() ? "空" : vectorText(e->ready, "P");
        p.drawText(24, height()-17, QString("t = %1       %2       就绪队列    %3").arg(time_).arg(state, waiting));
        p.setPen(QColor("#afb3b6"));
        p.drawText(rect().adjusted(0,height()-43,-24,0), Qt::AlignRight | Qt::AlignVCenter,
                   "色块表示运行，虚线表示等待");
        if (hasFocus()) {
            p.setPen(QColor("#9ed6bf"));
            p.setBrush(Qt::NoBrush);
            p.drawRect(rect().adjusted(0,0,-1,-1));
        }
    }
};

class LabRow final : public QPushButton {
    QString question_, strategies_;
public:
    LabRow(QString title, QString question, QString strategies)
        : QPushButton(title), question_(question), strategies_(strategies) {
        setAccessibleDescription(question + " " + strategies);
        setCursor(Qt::PointingHandCursor);
        setMinimumHeight(62);
        setMaximumHeight(98);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        bool active = underMouse() || hasFocus();
        if (active) p.fillRect(rect(), QColor(isDown() ? "#30433d" : "#232b29"));
        p.setPen(QColor("#36383b"));
        p.drawLine(0,0,width(),0);
        auto draw = [&](int left, int right, int size, QColor color, QString value, bool bold = false) {
            QFont f = font();
            f.setPixelSize(size);
            f.setBold(bold);
            p.setFont(f);
            p.setPen(color);
            p.drawText(QRect(left,0,right-left,height()), Qt::AlignVCenter,
                       p.fontMetrics().elidedText(value, Qt::ElideRight, right-left));
        };
        int second = width() * .21, third = width() * .60;
        draw(12, second, 18, active ? "#afe2cb" : "#f2f2ef", text(), true);
        draw(second, third, 14, "#d2d4d3", question_);
        draw(third, width()-45, 13, "#a3a7aa", strategies_);
        draw(width()-35, width(), 19, active ? "#afe2cb" : "#a3a7aa", "→");
    }
};

class Dashboard final : public QWidget {
    QLabel* recent_;
    int last_ = 0;
    QPushButton* resume_;
public:
    SchedulePreview* preview = new SchedulePreview;
    explicit Dashboard(QListWidget* nav) {
        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(48, 36, 48, 30);
        root->setSpacing(0);
        root->addWidget(label("操作系统算法实验", "title"));
        root->addSpacing(24);
        auto* header = new QHBoxLayout;
        header->addWidget(label("时间片轮转示例", "section"));
        header->addSpacing(16);
        header->addWidget(new QLabel("时间片 = 2"));
        header->addStretch();
        auto* hint = label("移动鼠标或按 ← → 查看各时刻");
        hint->setWordWrap(false);
        header->addWidget(hint);
        root->addLayout(header);
        root->addSpacing(12);
        root->addWidget(preview, 4);
        root->addSpacing(32);
        const QStringList titles = {"CPU 调度", "页面置换", "银行家算法", "磁盘调度"};
        const QStringList questions = {"哪个进程先获得 CPU？", "内存已满，换出哪一页？",
                                       "现有资源能让所有进程完成吗？", "怎样安排访问顺序能减少寻道？"};
        const QStringList strategies = {"FCFS   SJF   SRTF   RR   Priority", "FIFO   LRU   CLOCK   OPT",
                                        "资源分配与安全序列", "FCFS   SSTF   SCAN   C-SCAN"};
        for (int i = 0; i < titles.size(); ++i) {
            auto* row = new LabRow(titles[i], questions[i], strategies[i]);
            root->addWidget(row, 1);
            connect(row, &QPushButton::clicked, this, [nav,i] { nav->setCurrentRow(i+1); });
        }
        auto* rule = new QFrame;
        rule->setObjectName("divider");
        rule->setFixedHeight(1);
        root->addWidget(rule);
        root->addSpacing(18);
        auto* footer = new QHBoxLayout;
        recent_ = label("实验中按 F11 全屏演示，按 Esc 退出全屏。");
        footer->addWidget(recent_, 1);
        resume_ = button("继续实验");
        resume_->setObjectName("primary");
        resume_->hide();
        footer->addWidget(resume_);
        connect(resume_, &QPushButton::clicked, this, [this,nav] { nav->setCurrentRow(last_); });
        root->addLayout(footer);
    }
    void remember(int index, const QString& title, const QString& result) {
        last_ = index;
        recent_->setText("上次查看    " + title.trimmed() + "    ·    " + (result.isEmpty() ? "等待有效输入" : result));
        resume_->show();
    }
};
}
