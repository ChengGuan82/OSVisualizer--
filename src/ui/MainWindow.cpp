#include "ui/MainWindow.h"
#include "ui/Dashboard.h"
#include "ui/QueueView.h"
#include "ui/Metrics.h"
#include "ui/Charts.h"
#include "ui/BankerWidget.h"
#include "ui/DiskSchedulerWidget.h"
#include <QtWidgets>
#include <stdexcept>

namespace {
QLabel* label(const QString& text, const char* name = "") {
    auto* l = new QLabel(text); l->setObjectName(name); l->setWordWrap(true); return l;
}
QPushButton* button(const QString& text, const char* name = "") {
    auto* b = new QPushButton(text); b->setObjectName(name); b->setCursor(Qt::PointingHandCursor); return b;
}
QTableWidget* table(const QStringList& headers, bool editable = false) {
    auto* t = new QTableWidget(0, headers.size()); t->setHorizontalHeaderLabels(headers);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    t->verticalHeader()->hide(); t->setAlternatingRowColors(true);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    if (!editable) t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    return t;
}
void cell(QTableWidget* t, int row, int column, const QString& value) {
    auto* item = new QTableWidgetItem(value); item->setTextAlignment(Qt::AlignCenter); t->setItem(row, column, item);
}
QString number(double n) { return QString::number(n, 'f', 2); }
QFrame* card(QVBoxLayout*& layout) {
    auto* frame = new QFrame; frame->setObjectName("card"); layout = new QVBoxLayout(frame);
    layout->setContentsMargins(16, 12, 16, 12); layout->setSpacing(9); return frame;
}
int integer(const QString& text) {
    bool ok = false; int value = text.trimmed().toInt(&ok);
    if (!ok) throw std::invalid_argument("输入必须为整数，请检查空白、文字或超出范围的数值");
    return value;
}
void writeCsv(QWidget* parent, const QString& name, const QString& contents) {
    QString path = QFileDialog::getSaveFileName(parent, "导出当前模拟结果", name, "CSV (*.csv)");
    if (path.isEmpty()) return;
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write((QString(QChar(0xFEFF)) + contents).toUtf8()) < 0 || !file.commit())
        QMessageBox::warning(parent, "导出失败", file.errorString());
}
}

MainWindow::MainWindow() {
    cpuRefresh_.setSingleShot(true); cpuRefresh_.setInterval(350);
    pageRefresh_.setSingleShot(true); pageRefresh_.setInterval(350);
    connect(&cpuRefresh_, &QTimer::timeout, this, [this] { runCpu(); });
    connect(&pageRefresh_, &QTimer::timeout, this, [this] { runPages(); });
    setWindowTitle("OS Lab · 操作系统算法可视化平台"); resize(1320, 960); setMinimumSize(1080, 760);
    auto palette = QApplication::palette();
    palette.setColor(QPalette::Window, QColor("#191a1c"));
    palette.setColor(QPalette::Base, QColor("#1b1d1f"));
    palette.setColor(QPalette::WindowText, QColor("#e5e6e4"));
    palette.setColor(QPalette::Text, QColor("#e5e6e4"));
    palette.setColor(QPalette::Button, QColor("#303235"));
    palette.setColor(QPalette::ButtonText, QColor("#e5e6e4"));
    palette.setColor(QPalette::Highlight, QColor("#39594e"));
    QApplication::setPalette(palette);
    QFile theme(":/icons/lab.qss");
    if (theme.open(QIODevice::ReadOnly)) setStyleSheet(QString::fromUtf8(theme.readAll()));
    const QIcon mark(":/icons/logo.svg");
    setWindowIcon(mark);
    auto* root = new QWidget;
    root->setObjectName("workspace");
    auto* layout = new QHBoxLayout(root);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    auto* sidebar = new QFrame;
    sidebar->setObjectName("sidebar");
    sidebar->setFixedWidth(194);
    auto* side = new QVBoxLayout(sidebar);
    side->setContentsMargins(15, 24, 15, 24);
    side->setSpacing(12);
    auto* brand = new QHBoxLayout;
    auto* icon = new QLabel;
    icon->setPixmap(mark.pixmap(30,30));
    brand->addWidget(icon);
    brand->addWidget(label("OS Lab", "brand"), 1);
    side->addLayout(brand);
    side->addWidget(label("操作系统算法可视化", "sideText"));
    side->addSpacing(26);
    auto* nav = new QListWidget;
    nav->setIconSize(QSize(21,21));
    nav->setCursor(Qt::PointingHandCursor);
    nav->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    for (const auto& [file, title] : std::vector<std::pair<QString,QString>>{
        {"home","实验首页"}, {"cpu","CPU 调度"}, {"pages","页面置换"}, {"bank","银行家算法"}, {"disk","磁盘调度"}})
        new QListWidgetItem(QIcon(":/icons/" + file + ".svg"), "  " + title, nav);
    side->addWidget(nav, 1);
    side->addWidget(label("版本 2.2", "sideText"));
    stack_ = new QStackedWidget;
    auto* home = new osvui::Dashboard(nav);
    stack_->addWidget(home);
    stack_->addWidget(buildCpu());
    stack_->addWidget(buildPages());
    banker_=new BankerWidget;
    disk_=new DiskSchedulerWidget;
    stack_->addWidget(osvui::scrollPage(banker_));
    stack_->addWidget(osvui::scrollPage(disk_));
    layout->addWidget(sidebar); layout->addWidget(stack_, 1); setCentralWidget(root);
    const QList<osvui::ReplayBar*> bars{cpuReplay_,pageReplay_,banker_->playback(),disk_->playback()};
    auto present=[this,sidebar,bars](bool on){
        if(on==presentation_ || stack_->currentIndex()==0)return;
        presentation_=on;
        sidebar->setVisible(!on);
        for(auto* bar:bars)bar->setFocusMode(on);
        for(auto* widget:stack_->findChildren<QWidget*>())
            if(widget->objectName()=="settings"||widget->property("parameters").toBool())
                widget->setVisible(!on);
        if(on){
            oldState_=windowState();
            showFullScreen();
        }else setWindowState(oldState_);
    };
    for(auto* bar:bars)bar->toggleFocus=[this,present]{present(!presentation_);};
    connect(new QShortcut(QKeySequence(Qt::Key_F11),this), &QShortcut::activated,this,[this,present]{present(!presentation_);});
    connect(new QShortcut(QKeySequence(Qt::Key_Escape),this), &QShortcut::activated,this,[present]{present(false);});
    auto remember=[this,nav,home](int row){
        QString value;
        if(row==1&&!schedule_.timeline.empty())
            value=QString("%1   ·   平均等待 %2   ·   CPU 利用率 %3%").arg(cpuAlgorithm_->currentText().section(" ·",0,0),
                number(schedule_.averageWaiting),number(schedule_.utilization*100));
        if(row==2&&!pages_.steps.empty())
            value=QString("%1   ·   已访问 %2 / %3   ·   全程缺页 %4").arg(pageAlgorithm_->currentText()).arg(step_+1).arg(pages_.steps.size()).arg(pages_.faults);
        if(row==3)value=banker_->summary();
        if(row==4)value=disk_->summary();
        home->remember(row,nav->item(row)->text(),value);
    };
    connect(nav,&QListWidget::currentRowChanged,this,[this,remember,present,bars](int row){
        int last=stack_->currentIndex();
        if(last>0){
            if(presentation_)present(false);
            bars[last-1]->stop();
            if(last==1&&cpuRefresh_.isActive())runCpu();
            if(last==2&&pageRefresh_.isActive())runPages();
            remember(last);
        }
        stack_->setCurrentIndex(row);
    });
    nav->setCurrentRow(0);
    setCpuExample(); runCpu(); runPages();
}

QWidget* MainWindow::buildCpu() {
    auto* page = new QWidget; auto* outer = new QVBoxLayout(page); outer->setContentsMargins(24, 18, 24, 18); outer->setSpacing(9);
    outer->addWidget(label("CPU 调度", "title"));
    QVBoxLayout* content; auto* params=card(content);params->setProperty("parameters",true);outer->addWidget(params);
    auto* controls = new QHBoxLayout;
    controls->addWidget(label("调度策略")); cpuAlgorithm_ = new QComboBox;
    cpuAlgorithm_->addItems({"FCFS · 先来先服务", "SJF · 短作业优先", "SRTF · 最短剩余时间", "RR · 时间片轮转", "Priority · 非抢占优先级"});
    controls->addWidget(cpuAlgorithm_, 1); controls->addWidget(label("时间片")); quantum_ = new QSpinBox; quantum_->setRange(1, 10000); quantum_->setValue(2); quantum_->setEnabled(false); controls->addWidget(quantum_);
    auto* run = button("立即更新"); controls->addWidget(run); content->addLayout(controls);
    auto* add = button("＋ 进程"); auto* remove = button("删除选中"); auto* example = button("载入示例");
    controls->addWidget(add); controls->addWidget(remove); controls->addWidget(example);
    input_ = table({"PID", "到达时间", "运行时间", "优先级（越小越优先）"}, true); input_->verticalHeader()->setDefaultSectionSize(26); input_->setFixedHeight(138); content->addWidget(input_);
    cpuMessage_ = label("", "message"); content->addWidget(cpuMessage_);
    cpuHelp_ = label("", "muted"); content->addWidget(cpuHelp_);
    cpuStats_ = new osvui::Metrics({"全程平均等待","全程平均周转","全程 CPU 利用率"}); outer->addWidget(cpuStats_);
    QVBoxLayout* result; outer->addWidget(card(result), 1);
    auto* liveHeading=new QHBoxLayout;
    liveHeading->addWidget(label("进程流转","section"));
    cpuEventText_=label("","muted");
    liveHeading->addWidget(cpuEventText_,1);
    cpuExport_=button("导出 CSV");
    liveHeading->addWidget(cpuExport_);
    result->addLayout(liveHeading);
    auto* queueScroll=new QScrollArea;
    queueScroll->setWidgetResizable(true);
    queueScroll->setFixedHeight(170);
    queue_=new osvui::QueueView;
    queueScroll->setWidget(queue_);
    result->addWidget(queueScroll);
    cpuReplay_=new osvui::ReplayBar;
    cpuReplay_->changed=[this](int step){renderCpu(step);};
    cpuReplay_->playingChanged=[this](bool playing){if(!playing)queue_->settle();};
    result->addWidget(cpuReplay_);
    auto* tabs=new QTabWidget;
    tabs->setMinimumHeight(254);
    ganttScroll_=new QScrollArea;
    ganttScroll_->setWidgetResizable(true);
    gantt_=new GanttChart;
    ganttScroll_->setWidget(gantt_);
    tabs->addTab(ganttScroll_,"甘特图   ·   橙色箭头表示到达");
    cpuResults_ = table({"PID", "完成时间", "等待时间", "周转时间", "带权周转"}); tabs->addTab(cpuResults_, "进程指标");
    cpuCompare_ = table({"策略", "平均等待", "平均周转", "CPU 利用率"}); tabs->addTab(cpuCompare_, "策略对比");
    result->addWidget(tabs, 1);
    connect(run, &QPushButton::clicked, this, [this] { runCpu(); });
    connect(example, &QPushButton::clicked, this, [this] { setCpuExample(); runCpu(); });
    connect(add, &QPushButton::clicked, this, [this] {
        if (input_->rowCount() >= 100) return;
        const QSignalBlocker blocker(input_);
        int pid = 1; QSet<int> used;
        for (int i = 0; i < input_->rowCount(); ++i) if (input_->item(i, 0)) used.insert(input_->item(i, 0)->text().toInt());
        while (used.contains(pid)) ++pid;
        int row = input_->rowCount(); input_->insertRow(row);
        cell(input_, row, 0, QString::number(pid)); cell(input_, row, 1, "0"); cell(input_, row, 2, "3"); cell(input_, row, 3, "1");
        runCpu();
    });
    connect(remove, &QPushButton::clicked, this, [this] {
        auto rows = input_->selectionModel()->selectedRows();
        std::sort(rows.begin(), rows.end(), [](const QModelIndex& a, const QModelIndex& b) { return a.row() > b.row(); });
        for (const auto& row : rows) input_->removeRow(row.row());
        runCpu();
    });
    connect(input_, &QTableWidget::itemChanged, this, [this] { invalidateCpu(); cpuRefresh_.start(); });
    connect(cpuAlgorithm_, &QComboBox::currentIndexChanged, this, [this](int index) { quantum_->setEnabled(index == 3); runCpu(); });
    connect(quantum_, &QSpinBox::valueChanged, this, [this] { runCpu(); });
    connect(cpuExport_, &QPushButton::clicked, this, [this] { exportCpu(); });
    outer->setSizeConstraint(QLayout::SetMinimumSize);
    auto* pageScroll = new QScrollArea; pageScroll->setWidgetResizable(true); pageScroll->setWidget(page);
    return pageScroll;
}

QWidget* MainWindow::buildPages() {
    auto* page = new QWidget; auto* outer = new QVBoxLayout(page); outer->setContentsMargins(24, 18, 24, 18); outer->setSpacing(9);
    outer->addWidget(label("页面置换", "title"));
    QVBoxLayout* input; auto* params=card(input);params->setProperty("parameters",true);outer->addWidget(params);
    auto* controls = new QHBoxLayout;
    controls->addWidget(label("置换策略")); pageAlgorithm_ = new QComboBox; pageAlgorithm_->addItems({"FIFO", "LRU", "CLOCK", "OPT"}); pageAlgorithm_->setCurrentIndex(2); controls->addWidget(pageAlgorithm_);
    controls->addWidget(label("物理块")); frameCount_ = new QSpinBox; frameCount_->setRange(1, 16); frameCount_->setValue(3); controls->addWidget(frameCount_); controls->addStretch();
    auto* example = button("恢复示例"); controls->addWidget(example); auto* run = button("从头演示"); controls->addWidget(run); input->addLayout(controls);
    references_ = new QLineEdit("7 0 1 2 0 3 0 4 2 3 0 3 2"); references_->setPlaceholderText("非负页面编号，空格或逗号分隔，最多 500 项"); input->addWidget(references_);
    pageMessage_ = label("", "message"); input->addWidget(pageMessage_);
    pageHelp_ = label("", "muted"); input->addWidget(pageHelp_);
    pageStats_ = new osvui::Metrics({"已访问","当前缺页","当前缺页率","全程缺页"}); outer->addWidget(pageStats_);
    QVBoxLayout* visual; outer->addWidget(card(visual));
    auto* heading = new QHBoxLayout; heading->addWidget(label("物理页框", "section")); heading->addStretch(); pageExport_ = button("导出 CSV"); heading->addWidget(pageExport_); visual->addLayout(heading);
    frames_ = new FrameChart; visual->addWidget(frames_);
    lruOrder_ = label("", "muted"); visual->addWidget(lruOrder_);
    pageReplay_=new osvui::ReplayBar;
    pageReplay_->changed=[this](int index){step_=index-1;renderStep();};
    visual->addWidget(pageReplay_);
    QVBoxLayout* history; outer->addWidget(card(history), 1); history->addWidget(label("访问记录", "section"));
    auto* tabs = new QTabWidget; pageHistory_ = table({}); tabs->addTab(pageHistory_, "页框变化");
    pageCompare_ = table({"策略", "访问次数", "缺页次数", "缺页率"}); tabs->addTab(pageCompare_, "策略对比"); history->addWidget(tabs);
    connect(run, &QPushButton::clicked, this, [this] { runPages(); });
    connect(example, &QPushButton::clicked, this, [this] {
        const QSignalBlocker a(references_), b(frameCount_);
        references_->setText("7 0 1 2 0 3 0 4 2 3 0 3 2"); frameCount_->setValue(3); runPages();
    });
    connect(references_, &QLineEdit::textChanged, this, [this] { invalidatePages(); pageRefresh_.start(); });
    connect(references_, &QLineEdit::returnPressed, this, [this] { runPages(); });
    connect(frameCount_, &QSpinBox::valueChanged, this, [this] { runPages(); });
    connect(pageAlgorithm_, &QComboBox::currentIndexChanged, this, [this] { runPages(); });
    connect(pageExport_, &QPushButton::clicked, this, [this] { exportPages(); });
    page->setMinimumHeight(840);
    auto* pageScroll = new QScrollArea; pageScroll->setWidgetResizable(true); pageScroll->setWidget(page);
    return pageScroll;
}

void MainWindow::setCpuExample() {
    const QSignalBlocker blocker(input_); input_->setRowCount(int(osvui::cpuExample.size()));
    for (int i = 0; i < input_->rowCount(); ++i) {
        const auto& p = osvui::cpuExample.at(i);
        int fields[] = {p.pid, p.arrival, p.burst, p.priority};
        for (int j = 0; j < 4; ++j) cell(input_, i, j, QString::number(fields[j]));
    }
    invalidateCpu();
}
std::vector<osv::Process> MainWindow::readProcesses() const {
    std::vector<osv::Process> processes;
    for (int i = 0; i < input_->rowCount(); ++i) {
        int fields[4];
        for (int j = 0; j < 4; ++j) fields[j] = integer(input_->item(i, j) ? input_->item(i, j)->text() : "");
        processes.push_back({fields[0], fields[1], fields[2], fields[3]});
    }
    return processes;
}
void MainWindow::invalidateCpu() {
    cpuMessage_->show();
    cpuEvents_.clear();finished_.clear();cpuReplay_->setCount(0);
    schedule_ = {}; cpuResults_->setRowCount(0); cpuCompare_->setRowCount(0); gantt_->setResult(schedule_);
    cpuExport_->setEnabled(false); cpuStats_->display(); cpuMessage_->setText("参数已变更，停止编辑后自动更新。");
}
void MainWindow::runCpu() {
    cpuRefresh_.stop();
    const QStringList explanations = {
        "FCFS：按到达顺序运行至完成；同一时刻到达按表格顺序。时间为整数，不计切换开销。",
        "SJF：每次从已到达进程中选运行时间最短者，非抢占；同值先到先服务。",
        "SRTF：新进程到达时比较剩余时间，必要时抢占；同值按到达时间、表格顺序。",
        "RR：每次最多运行一个时间片；片末先接收新到达进程，再将未完成进程放回队尾。",
        "Priority：数值越小越优先，非抢占；同值按到达时间、表格顺序。"};
    cpuHelp_->setText(explanations[cpuAlgorithm_->currentIndex()]);
    invalidateCpu();
    try {
        const auto input = readProcesses();
        schedule_ = osv::StandardScheduler(static_cast<osv::Scheduling>(cpuAlgorithm_->currentIndex()), quantum_->value()).run(input);
        cpuResults_->setRowCount(int(schedule_.processes.size()));
        for (int i = 0; i < int(schedule_.processes.size()); ++i) {
            const auto& r = schedule_.processes[i];
            const QStringList values = {QString("P%1").arg(r.pid), QString::number(r.completion), QString::number(r.waiting), QString::number(r.turnaround), number(r.weightedTurnaround)};
            for (int j = 0; j < values.size(); ++j) cell(cpuResults_, i, j, values[j]);
        }
        gantt_->setResult(schedule_);
        cpuEvents_=osv::cpuEvents(schedule_,static_cast<osv::Scheduling>(cpuAlgorithm_->currentIndex()));
        for(const auto& event:cpuEvents_)if(event.action==osv::CpuAction::Finish)finished_.push_back(event.subject);
        cpuReplay_->setCount(int(cpuEvents_.size()));
        cpuStats_->display({number(schedule_.averageWaiting), number(schedule_.averageTurnaround), number(100 * schedule_.utilization)+"%"});
        cpuCompare_->setRowCount(5);
        for (int i = 0; i < 5; ++i) {
            auto r = osv::StandardScheduler(static_cast<osv::Scheduling>(i), quantum_->value()).run(input);
            cell(cpuCompare_, i, 0, cpuAlgorithm_->itemText(i).section(" ·", 0, 0)); cell(cpuCompare_, i, 1, number(r.averageWaiting)); cell(cpuCompare_, i, 2, number(r.averageTurnaround)); cell(cpuCompare_, i, 3, number(r.utilization * 100) + "%");
        }
        cpuExport_->setEnabled(true); cpuMessage_->hide();
    } catch (const std::exception& e) { cpuMessage_->setText(QString("无法模拟：%1").arg(QString::fromUtf8(e.what()))); }
}
void MainWindow::renderCpu(int step) {
    if(cpuEvents_.empty()){
        queue_->display({0,-1,-1,0,0,osv::CpuAction::Idle,{}},{},0,1,false);
        cpuEventText_->clear();
        cpuEventIndex_=0;
        return;
    }
    const QStringList pick={"按到达顺序取队首","选运行时间最短者","选剩余时间最短者","取队首，运行 min(时间片, 剩余时间)","选优先级数值最小者"};
    const int policy=cpuAlgorithm_->currentIndex();
    QStringList code={"ready ← ∅，按到达时间排序","ready.insert(新到达进程)",
                      "if ready.empty() and CPU 空闲 → 等待到达","CPU ← "+pick[policy],
                      "if remaining = 0 → completion[PID] ← t"};
    if(policy==3)code<<"接收片末到达进程后，ready.push_back(未完成进程)";
    if(policy==2)code<<"若出现更短任务，抢占并按剩余时间重新排队";
    osv::CpuEvent initial{0,-1,-1,0,0,osv::CpuAction::Idle,{}};
    const auto& e=step?cpuEvents_[step-1]:initial;
    int line=0;
    QString message="队首在左侧。下方甘特图随回放展开。";
    const QString pid=QString("P%1").arg(e.subject);
    if(step)switch(e.action){
    case osv::CpuAction::Arrive: line=1;message=pid+" 到达，进入就绪队列";break;
    case osv::CpuAction::Idle: line=2;message="暂无就绪进程，CPU 空闲";break;
    case osv::CpuAction::Dispatch: line=3;message=pid+" 获得 CPU";break;
    case osv::CpuAction::Finish: line=4;message=pid+" 完成运行";break;
    case osv::CpuAction::Requeue: line=5;message=pid+" 时间片用完，返回队尾";break;
    case osv::CpuAction::Preempt: line=5;message=pid+" 被抢占，重新进入就绪队列";break;
    }
    cpuReplay_->showCode(code,line);
    cpuEventText_->setText(QString("t = %1    ·    %2").arg(e.time).arg(message));
    std::vector<int> done;
    for(const auto& p:finished_)if(int(done.size())<e.completed)done.push_back(p);
    queue_->display(e,done,int(schedule_.arrivals.size()),cpuReplay_->rate(),step==cpuEventIndex_+1);
    cpuEventIndex_=step;
    const int x=gantt_->showTime(step?e.time:0);
    ganttScroll_->ensureVisible(x,40,60,0);
}
void MainWindow::invalidatePages() {
    pages_ = {}; pageReplay_->setCount(0); pageCompare_->setRowCount(0); pageHistory_->setColumnCount(0);
    pageExport_->setEnabled(false); pageMessage_->setText("停止输入后自动更新；支持空格、逗号、分号分隔。");
}
void MainWindow::runPages() {
    pageRefresh_.stop();
    const QStringList explanations = {
        "FIFO：缺页时换出最早装入的页面；命中不改变换出顺序。修改参数后回到第 0 步。",
        "LRU：每次访问后将该物理块移到最近使用端；有空闲块先填空，满后缺页才换出队首。",
        "CLOCK：命中置 R=1；缺页扫描时将 R=1 清零，遇 R=0 换入，随后指针前移。",
        "OPT：缺页时换出未来最晚再访问（或不再访问）的页面；使用完整序列作为离线最优基线。"};
    pageHelp_->setText(explanations[pageAlgorithm_->currentIndex()]);
    invalidatePages();
    try {
        std::vector<int> refs;
        const auto tokens = references_->text().split(QRegularExpression("[\\s,，;；]+"), Qt::SkipEmptyParts);
        for (const auto& token : tokens) refs.push_back(integer(token));
        pages_ = osv::StandardReplacement(static_cast<osv::Replacement>(pageAlgorithm_->currentIndex())).run(refs, frameCount_->value());
        pageCompare_->setRowCount(4);
        for (int i = 0; i < 4; ++i) {
            auto r = osv::StandardReplacement(static_cast<osv::Replacement>(i)).run(refs, frameCount_->value());
            cell(pageCompare_, i, 0, pageAlgorithm_->itemText(i)); cell(pageCompare_, i, 1, QString::number(refs.size())); cell(pageCompare_, i, 2, QString::number(r.faults)); cell(pageCompare_, i, 3, number(r.faultRate * 100) + "%");
        }
        pageHistory_->setRowCount(frameCount_->value() + 2);
        QStringList rows; for (int i = 0; i < frameCount_->value(); ++i) rows << QString("页框 %1").arg(i + 1); rows << "结果" << "淘汰页";
        pageHistory_->setVerticalHeaderLabels(rows); pageHistory_->verticalHeader()->show();
        pageHistory_->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed); pageHistory_->horizontalHeader()->setDefaultSectionSize(66);
        pageExport_->setEnabled(true); pageReplay_->setCount(int(pages_.steps.size()));
    } catch (const std::exception& e) { pageMessage_->setText(QString("无法模拟：%1").arg(QString::fromUtf8(e.what()))); }
}
void MainWindow::renderStep() {
    const bool has = !pages_.steps.empty(); const int count = frameCount_->value();
    frames_->setStep(step_ < 0 ? nullptr : &pages_.steps[step_], count, static_cast<osv::Replacement>(pageAlgorithm_->currentIndex()));
    lruOrder_->setVisible(pageAlgorithm_->currentIndex() == 1);
    if (pageAlgorithm_->currentIndex() == 1) {
        QStringList order;
        if (step_ >= 0) for (int f : pages_.steps[step_].lruOrder)
            order << QString("页框 %1〔页 %2〕").arg(f + 1).arg(pages_.steps[step_].frames[f]);
        QString candidate = "存在空闲块，下次缺页先填空，不换出页面。";
        if (step_ >= 0 && pages_.steps[step_].nextVictim >= 0) {
            int f = pages_.steps[step_].nextVictim;
            candidate = QString("若下一次访问缺页，将换出页框 %1〔页 %2〕；若命中，只更新顺序。").arg(f + 1).arg(pages_.steps[step_].frames[f]);
        }
        lruOrder_->setText(QString("LRU 顺序（最久未访问 → 最近访问）：%1\n%2").arg(order.isEmpty() ? "尚未访问" : order.join(" → "), candidate));
    }
    if(has){
        const QStringList victims={"淘汰最早装入的页","淘汰最久未使用的页","从指针开始清除 R=1，遇到 R=0 换入并前移","淘汰未来最晚使用的页"};
        const QStringList hits={"命中，保持装入顺序","命中，更新最近访问顺序","命中，置访问位 R=1","命中，保留当前页框"};
        const int policy=pageAlgorithm_->currentIndex();
        int line=0;
        if(step_>=0){
            const auto& access=pages_.steps[step_];
            line=!access.fault?1:access.replacedPage<0?2:3;
        }
        pageReplay_->showCode({"初始化页框，按顺序读取访问串",hits[policy],"缺页且有空闲块，装入新页","缺页且无空闲块，"+victims[policy]},line);
    }
    int faults = 0;
    pageHistory_->setColumnCount(step_ + 1);
    for (int i = 0; i <= step_; ++i) {
        const auto& s = pages_.steps[i]; faults += s.fault;
        pageHistory_->setHorizontalHeaderItem(i, new QTableWidgetItem(QString("%1: %2").arg(i + 1).arg(s.requestedPage)));
        for (int f = 0; f < count; ++f) {
            cell(pageHistory_, f, i, s.frames[f] < 0 ? "—" : QString::number(s.frames[f]));
            if (f == s.touchedFrame) pageHistory_->item(f, i)->setBackground(QColor(s.fault ? "#614027" : "#314a40"));
        }
        cell(pageHistory_, count, i, s.fault ? "缺页" : "命中"); cell(pageHistory_, count + 1, i, s.replacedPage < 0 ? "—" : QString::number(s.replacedPage));
    }
    if (step_ >= 0) pageHistory_->scrollToItem(pageHistory_->item(0, step_));
    if (has) pageStats_->display({QString::number(step_ + 1), QString::number(faults),
        number(step_ < 0 ? 0 : faults * 100.0 / (step_ + 1))+"%", QString::number(pages_.faults)});
    else pageStats_->display();
    if (!has) return;
    if (step_ < 0) pageMessage_->setText("初始页框为空。点击下一步，处理第一次访问。");
    else {
        const auto& s = pages_.steps[step_];
        QString message = QString("访问页 %1 → %2；页框 %3；%4").arg(s.requestedPage).arg(s.fault ? "缺页" : "命中").arg(s.touchedFrame + 1).arg(s.replacedPage < 0 ? "没有淘汰页面" : QString("淘汰页 %1").arg(s.replacedPage));
        if (pageAlgorithm_->currentIndex() == 2) {
            QStringList cleared; for (int f : s.clearedFrames) cleared << QString::number(f + 1);
            message += QString("；访问位清零：%1；下次从页框 %2 扫描").arg(cleared.isEmpty() ? "无" : cleared.join(", ")).arg(s.hand + 1);
        }
        pageMessage_->setText(message);
    }
}

void MainWindow::exportCpu() {
    if (schedule_.processes.empty()) return;
    QString text = QString("algorithm,quantum\n%1,%2\n\npid,arrival,burst,priority\n").arg(cpuAlgorithm_->currentText()).arg(quantum_->value());
    for (const auto& p : readProcesses()) text += QString("%1,%2,%3,%4\n").arg(p.pid).arg(p.arrival).arg(p.burst).arg(p.priority);
    text += "\npid,completion,waiting,turnaround,weighted_turnaround\n";
    for (const auto& r : schedule_.processes) text += QString("%1,%2,%3,%4,%5\n").arg(r.pid).arg(r.completion).arg(r.waiting).arg(r.turnaround).arg(number(r.weightedTurnaround));
    text += "\npid,start,end\n"; for (const auto& s : schedule_.timeline) text += QString("%1,%2,%3\n").arg(s.pid).arg(s.start).arg(s.end);
    text += QString("\naverage_waiting,average_turnaround,utilization_percent\n%1,%2,%3\n").arg(number(schedule_.averageWaiting), number(schedule_.averageTurnaround), number(schedule_.utilization * 100));
    writeCsv(this, "cpu-simulation.csv", text);
}
void MainWindow::exportPages() {
    if (pages_.steps.empty()) return;
    QString text = QString("algorithm,frames\n%1,%2\n\nstep,page,fault,evicted,next_hand,lru_next_victim,lru_order_oldest_to_newest").arg(pageAlgorithm_->currentText()).arg(frameCount_->value());
    for (int i = 0; i < frameCount_->value(); ++i) text += QString(",frame_%1,reference_bit_%1").arg(i + 1);
    text += "\n"; int i = 0;
    for (const auto& s : pages_.steps) {
        QStringList order; for (int f : s.lruOrder) order << QString::number(f + 1);
        text += QString("%1,%2,%3,%4,%5,%6,%7").arg(++i).arg(s.requestedPage).arg(s.fault ? 1 : 0).arg(s.replacedPage).arg(s.hand + 1).arg(s.nextVictim < 0 ? -1 : s.nextVictim + 1).arg(order.join(" > "));
        for (int f = 0; f < frameCount_->value(); ++f) text += QString(",%1,%2").arg(s.frames[f]).arg(s.referenceBits[f]);
        text += "\n";
    }
    text += QString("\nfaults,fault_rate_percent\n%1,%2\n").arg(pages_.faults).arg(number(pages_.faultRate * 100));
    writeCsv(this, "page-simulation.csv", text);
}

bool MainWindow::smokeTest(const QString& directory) {
    // Exercise the same slots/widgets as interactive use, with no external service.
    if (schedule_.processes.size() != 4 || pages_.steps.size() != 13 || !pageReplay_->available()) return false;
    for (int i = 0; i < 5; ++i) { cpuAlgorithm_->setCurrentIndex(i); if (schedule_.processes.size() != 4) return false; }
    auto* nav=findChild<QListWidget*>();
    if(!nav||stack_->currentIndex()!=0)return false;
    if(!directory.isEmpty()){
        if(!QDir().mkpath(directory)||!grab().save(directory+"/home.png"))return false;
    }
    auto* home=static_cast<osvui::Dashboard*>(stack_->widget(0));
    for (int key : {Qt::Key_Right, Qt::Key_Left}) {
        QKeyEvent press(QEvent::KeyPress, key, Qt::NoModifier);
        QApplication::sendEvent(home->preview, &press);
        if (home->preview->currentTime() != (key == Qt::Key_Right ? 3 : 2)) return false;
    }
    auto choices=home->findChildren<QPushButton*>();
    if(choices.size()<4)return false;
    choices.first()->click();
    if(stack_->currentIndex()!=1)return false;
    cpuAlgorithm_->setCurrentIndex(3); runCpu();
    if(!cpuReplay_->smokeTest())return false;
    cpuReplay_->seek(5);
    if(cpuReplay_->activeLine()!=5||cpuEvents_[4].ready!=std::vector<int>({2,3,1}))return false;
    cpuReplay_->toggleFocus();
    if(!presentation_||nav->isVisible())return false;
    cpuReplay_->toggleFocus();
    if(presentation_||cpuReplay_->current()!=5)return false;
    cpuReplay_->seek(15);
    if (!directory.isEmpty()) {
        if (!QDir().mkpath(directory)) return false;
        queue_->settle(); QApplication::processEvents();
        if (!grab().save(directory + "/cpu.png")) return false;
    }
    input_->item(0, 2)->setText("0"); runCpu(); if (!schedule_.processes.empty() || cpuExport_->isEnabled()) return false;
    setCpuExample(); runCpu();
    nav->setCurrentRow(0);
    choices.last()->click();
    if(stack_->currentIndex()!=1)return false;
    nav->setCurrentRow(2);
    for (int i = 0; i < 4; ++i) { pageAlgorithm_->setCurrentIndex(i); if (pages_.steps.size() != 13) return false; }
    pageAlgorithm_->setCurrentIndex(2); runPages();
    if(!pageReplay_->smokeTest())return false;
    pageReplay_->seek(8);
    if(step_!=7||pageReplay_->activeLine()!=3)return false;
    if (!directory.isEmpty()) {
        QApplication::processEvents();
        if (!grab().save(directory + "/paging.png")) return false;
    }
    pageAlgorithm_->setCurrentIndex(1); pageReplay_->seek(4);
    if (pages_.steps[step_].nextVictim != 1) return false;
    pageReplay_->seek(5); if (pages_.steps[step_].nextVictim != 2) return false;
    pageReplay_->seek(4); if (pages_.steps[step_].nextVictim != 1) return false;
    pageReplay_->seek(8);
    if (!directory.isEmpty()) {
        QApplication::processEvents();
        if (!grab().save(directory + "/lru.png")) return false;
    }
    references_->setText("1 x 2"); runPages(); if (!pages_.steps.empty() || pageReplay_->available()) return false;
    references_->setText("1 2 3"); runPages(); frameCount_->setValue(1);
    if (pages_.steps.size() != 3 || !pageExport_->isEnabled() || step_ != -1) return false;
    references_->setText("4 5 4");
    if (!pages_.steps.empty() || !pageRefresh_.isActive()) return false;
    QMetaObject::invokeMethod(&pageRefresh_, "timeout", Qt::DirectConnection);
    if (pages_.steps.size() != 3 || pages_.steps[0].requestedPage != 4) return false;
    if(!banker_->smokeTest()||!disk_->smokeTest())return false;
    if(!directory.isEmpty()){
        resize(1320,860);
        nav->setCurrentRow(3);banker_->showExampleStep(2);QApplication::processEvents();
        if(!grab().save(directory+"/banker.png"))return false;
        resize(1080,760);
        banker_->findChild<QSlider*>()->setValue(2);
        QApplication::processEvents();
        if(!grab().save(directory+"/banker-compare.png"))return false;
        resize(1320,1100);
        nav->setCurrentRow(4);disk_->showExampleStep(10);QApplication::processEvents();
        if(!grab().save(directory+"/disk.png"))return false;
    }
    return true;
}
