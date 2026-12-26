#include "ui/BankerWidget.h"
#include "ui/BankerFlow.h"
using namespace osvui;
BankerWidget::BankerWidget(QWidget* parent):QWidget(parent) {
    auto* root=new QVBoxLayout(this);
    root->setSizeConstraint(QLayout::SetMinimumSize);
    root->setContentsMargins(24,12,24,12);
    root->setSpacing(7);
    auto* heading=new QHBoxLayout;
    heading->addWidget(label("银行家算法","title"),1);
    auto* formula=label("剩余需求  =  最大需求  −  已分配");
    formula->setWordWrap(false);
    heading->addWidget(formula);
    root->addLayout(heading);

    auto* controls=new QHBoxLayout;
    processCount_=new QSpinBox;processCount_->setRange(1,30);processCount_->setValue(5);
    resourceCount_=new QSpinBox;resourceCount_->setRange(1,8);resourceCount_->setValue(3);
    controls->addWidget(label("进程数"));controls->addWidget(processCount_);
    controls->addWidget(label("资源种类"));controls->addWidget(resourceCount_);
    available_=new QLineEdit;
    controls->addWidget(label("初始可用资源"));controls->addWidget(available_,1);
    example_=new QComboBox;example_->addItems({"经典安全状态","非安全状态","Need 全为 0"});
    controls->addWidget(example_);
    auto* load=button("载入示例");controls->addWidget(load);
    auto* settings=new QWidget;
    settings->setObjectName("settings");
    settings->setLayout(controls);
    controls->setContentsMargins(0,0,0,0);
    root->addWidget(settings);
    allocation_=table({},true);max_=table({},true);need_=table({});
    for(auto* t:{allocation_,max_,need_}){t->setParent(this);t->hide();}

    auto* monitor=new QHBoxLayout;
    QVBoxLayout *pool,*transfer;
    monitor->addWidget(card(pool),4);
    monitor->addWidget(card(transfer),6);
    pool->setContentsMargins(14,10,14,10);
    transfer->setContentsMargins(14,10,14,10);
    auto* legend=new QHBoxLayout;
    legend->addWidget(label("系统资源池","section"),1);
    legend->addWidget(label("<span style='color:#9ed6bf'>可用</span>  /  总量"));
    pool->addLayout(legend);
    bars_=new QHBoxLayout;
    pool->addLayout(bars_,1);
    transfer->addWidget(label("资源流向","section"));
    flow_=new BankerFlow;
    flow_->setMinimumWidth(425);
    transfer->addWidget(flow_,1);
    root->addLayout(monitor);

    auto* processes=new QWidget;
    cards_=new QGridLayout(processes);
    cards_->setContentsMargins(0,0,0,0);
    cards_->setSpacing(10);
    cards_->setSizeConstraint(QLayout::SetMinimumSize);
    cardScroll_=new QScrollArea;
    cardScroll_->setWidgetResizable(true);
    cardScroll_->setWidget(processes);
    cardScroll_->setMinimumHeight(168);
    cardScroll_->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Ignored);
    root->addWidget(cardScroll_,1);
    QVBoxLayout* trace;
    root->addWidget(card(trace));
    trace->setContentsMargins(16,8,16,8);
    trace->setSpacing(6);
    auto* progress=new QHBoxLayout;
    status_=label("","section");
    sequence_=label("");
    progress->addWidget(status_,1);
    progress->addWidget(sequence_,1);
    trace->addLayout(progress);
    message_=label("");trace->addWidget(message_);
    replay_=new ReplayBar;trace->addWidget(replay_);
    refresh_.setSingleShot(true);refresh_.setInterval(350);
    connect(&refresh_,&QTimer::timeout,this,[this]{calculate();});
    for(auto* t:{allocation_,max_})connect(t,&QTableWidget::itemChanged,this,[this]{invalidate();refresh_.start();});
    connect(available_,&QLineEdit::textChanged,this,[this]{invalidate();refresh_.start();});
    for(auto* spin:{processCount_,resourceCount_})connect(spin,&QSpinBox::valueChanged,this,[this]{resizeMatrices();calculate();});
    connect(load,&QPushButton::clicked,this,[this]{loadExample();});
    replay_->speedChanged=[this](double rate){flow_->setRate(rate);};
    replay_->playingChanged=[this](bool playing){if(!playing)flow_->settle();};
    replay_->changed=[this](int step){render(step);};loadExample();
}
void BankerWidget::resizeMatrices(){
    const int n=processCount_->value(),m=resourceCount_->value();QStringList cols,rows;
    for(int j=0;j<m;++j)cols<<QString("R%1").arg(j);
    for(int i=0;i<n;++i)rows<<QString("P%1").arg(i);
    for(auto* t:{allocation_,max_,need_}){
        QSignalBlocker blocker(t);t->setRowCount(n);t->setColumnCount(m);t->setHorizontalHeaderLabels(cols);t->setVerticalHeaderLabels(rows);t->verticalHeader()->show();
        t->horizontalHeader()->setMinimumSectionSize(52);
        for(int i=0;i<n;++i)for(int j=0;j<m;++j)if(!t->item(i,j))cell(t,i,j,t==need_?"—":"0");
    }
    // Preserve existing resource quantities when growing/shrinking dimensions.
    auto fields=available_->text().split(QRegularExpression("[\\s,，;；]+"),Qt::SkipEmptyParts);
    while(fields.size()<m)fields<<"0";
    while(fields.size()>m)fields.removeLast();
    const QSignalBlocker blocker(available_);available_->setText(fields.join(" "));
}
void BankerWidget::loadExample(){
    QSignalBlocker a(processCount_),b(resourceCount_),c(available_),d(allocation_),e(max_);
    processCount_->setValue(5);resourceCount_->setValue(3);resizeMatrices();
    available_->setText(example_->currentIndex()==1?"0 0 0":"3 3 2");
    const int alloc[5][3]={{0,1,0},{2,0,0},{3,0,2},{2,1,1},{0,0,2}};
    const int maximum[5][3]={{7,5,3},{3,2,2},{9,0,2},{2,2,2},{4,3,3}};
    for(int i=0;i<5;++i)for(int j=0;j<3;++j){cell(allocation_,i,j,QString::number(alloc[i][j]));cell(max_,i,j,QString::number(example_->currentIndex()==2?alloc[i][j]:maximum[i][j]));}
    calculate();
}
osv::BankerInput BankerWidget::input()const{
    osv::BankerInput v;v.available=numbers(available_->text());
    if(int(v.available.size())!=resourceCount_->value())throw std::invalid_argument("Available 数量必须等于资源种类数");
    for(int i=0;i<processCount_->value();++i){
        std::vector<int> a,m;for(int j=0;j<resourceCount_->value();++j){a.push_back(integer(allocation_->item(i,j)->text()));m.push_back(integer(max_->item(i,j)->text()));}
        v.allocation.push_back(a);v.max.push_back(m);
    }return v;
}
void BankerWidget::invalidate(){
    flow_->clear();valid_=false;result_={};replay_->setCount(0);
    for(auto* state:states_)state->clear();
    for(auto* g:gauges_){g->setValue(0);g->parentWidget()->findChild<QLabel*>()->setText("等待有效输入");}
    for(auto* t:texts_)t->setText("等待有效输入");
    cardScroll_->setEnabled(false);
    for(auto* text:texts_)text->parentWidget()->setStyleSheet({});
    status_->setStyleSheet("color:#eab880");
    status_->setText("等待有效输入");message_->setText("参数变更后自动重新检查；旧轨迹已清除。");sequence_->clear();
    for(int i=0;i<need_->rowCount();++i)for(int j=0;j<need_->columnCount();++j)cell(need_,i,j,"—");
}
void BankerWidget::calculate(){
    refresh_.stop();invalidate();
    try{
        input_=input();result_=osv::BankerAlgorithm().run(input_);valid_=true;rebuildVisuals();
        for(int i=0;i<need_->rowCount();++i)for(int j=0;j<need_->columnCount();++j)cell(need_,i,j,QString::number(result_.need[i][j]));
        replay_->setCount(int(result_.steps.size())*4);
    }catch(const std::exception& e){message_->setText(QString::fromUtf8(e.what()));}
}
void BankerWidget::rebuildVisuals(){
    cardScroll_->setEnabled(true);
    states_.clear();gauges_.clear();texts_.clear();
    for(auto* layout:std::vector<QLayout*>{cards_,bars_})while(auto* item=layout->takeAt(0)){delete item->widget();delete item;}
    int largest=1;
    for(int j=0;j<resourceCount_->value();++j){int total=input_.available[j];for(const auto& row:input_.allocation)total+=row[j];largest=std::max(largest,total);}
    for(int j=0;j<resourceCount_->value();++j){
        int total=input_.available[j];for(const auto& row:input_.allocation)total+=row[j];
        auto* frame=new QWidget;
        auto* column=new QVBoxLayout(frame);
        column->setContentsMargins(0,0,0,0);
        column->setSpacing(5);
        auto* gauge=new QProgressBar;
        gauge->setOrientation(Qt::Vertical);
        gauge->setRange(0,std::max(1,total));
        gauge->setValue(input_.available[j]);
        gauge->setFixedSize(resourceCount_->value()>5?22:36,std::max(1,int(74.0*total/largest)));
        gauge->setTextVisible(false);
        gauge->setStyleSheet("QProgressBar{background:#4b5054;border:none;border-radius:4px;}"
            "QProgressBar::chunk{background:#a4d8c1;border-radius:3px;}");
        column->addStretch();
        column->addWidget(gauge,0,Qt::AlignHCenter);
        auto* caption=label("");
        caption->setWordWrap(false);
        caption->setAlignment(Qt::AlignCenter);
        column->addWidget(caption);
        bars_->addWidget(frame,1);
        gauges_.push_back(gauge);
    }
    for(int i=0;i<processCount_->value();++i){
        QVBoxLayout* column;
        auto* frame=card(column);
        column->setContentsMargins(14,10,14,10);
        column->setSpacing(5);
        auto* heading=new QHBoxLayout;
        auto* state=label("");
        states_.push_back(state);
        heading->addWidget(state,1);
        auto* edit=button("编辑");
        edit->setAccessibleName(QString("编辑 P%1").arg(i));
        edit->setObjectName("edit");
        heading->addWidget(edit);
        column->addLayout(heading);
        auto* text=label("");
        text->setTextFormat(Qt::RichText);
        text->setWordWrap(false);
        column->addWidget(text,1);
        column->setStretch(0,1);
        column->setStretch(1,3);
        texts_.push_back(text);
        cards_->addWidget(frame,i/3,i%3);
        connect(edit,&QPushButton::clicked,this,[this,i]{
            replay_->stop();QDialog dialog(this);dialog.setWindowTitle(QString("P%1 · 资源设置").arg(i));auto* layout=new QVBoxLayout(&dialog);auto* form=new QFormLayout;layout->addLayout(form);
            std::vector<QSpinBox*> allocated,maximum;
            for(int j=0;j<resourceCount_->value();++j){auto* a=new QSpinBox;auto* m=new QSpinBox;a->setRange(0,1000000);m->setRange(0,1000000);a->setValue(integer(allocation_->item(i,j)->text()));m->setValue(integer(max_->item(i,j)->text()));form->addRow(QString("R%1 已分配").arg(j),a);form->addRow(QString("R%1 最大需求").arg(j),m);allocated.push_back(a);maximum.push_back(m);}
            auto* buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);layout->addWidget(buttons);connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
            while(dialog.exec()==QDialog::Accepted){
                bool ok=true;
                for(int j=0;j<resourceCount_->value();++j)
                    if(allocated[j]->value()>maximum[j]->value()){
                        QMessageBox::warning(&dialog,"资源设置",QString("R%1 的最大需求不能小于已分配量。").arg(j));
                        ok=false;
                        break;
                    }
                if(ok)break;
            }
            if(dialog.result()!=QDialog::Accepted)return;
            {QSignalBlocker a(allocation_),m(max_);for(int j=0;j<resourceCount_->value();++j){cell(allocation_,i,j,QString::number(allocated[j]->value()));cell(max_,i,j,QString::number(maximum[j]->value()));}}
            invalidate();refresh_.start();
        });
    }
}
// Four deterministic snapshots per algorithm check. Seeking never depends on
// animation timing: the bars and cards always show the selected snapshot.
void BankerWidget::render(int step){
    if(!valid_)return;
    renderVisuals(step);
}
void BankerWidget::renderVisuals(int step){
    const int phase=step?(step-1)%4+1:0;
    const int completed=step/4;
    const auto* current=step?&result_.steps[(step-1)/4]:nullptr;
    std::vector<int> pool=current?current->workBefore:input_.available;
    if(current&&phase==3&&current->canFinish)
        for(int j=0;j<resourceCount_->value();++j)pool[j]-=result_.need[current->processId][j];
    if(current&&phase==4)pool=current->workAfter;
    std::vector<bool> done(processCount_->value(),false);
    QStringList sequence;
    for(int k=0;k<completed;++k)if(result_.steps[k].canFinish){done[result_.steps[k].processId]=true;sequence<<QString("P%1").arg(result_.steps[k].processId);}
    const bool end=step==int(result_.steps.size())*4;
    const bool stuck=end&&!result_.safe;
    int line=phase;
    if(phase>=3&&!current->canFinish)line=5;
    if(end)line=stuck?7:6;
    replay_->showCode({"Work ← Available, Finish[*] ← false","for i where Finish[i] = false",
        "if Need[i] ≤ Work  （逐类比较）","可用 ← Work − Need[i]，模拟运行","Work ← Work + Allocation[i], Finish[i] ← true",
        "无法满足，跳过并保持 Work 不变","归还资源，全部 Finish 为 true，返回安全序列","整轮无进展且仍有未完成进程，判为不安全"},line);
    status_->setText(end?(result_.safe?"SAFE · 已找到安全序列":"UNSAFE · 所有剩余进程都缺少资源，无法继续（不等于已经死锁）"):
        QString("正在寻找安全序列 · 已完成 %1 / %2 个进程").arg(sequence.size()).arg(processCount_->value()));
    status_->setStyleSheet(stuck?"color:#eab880":"color:#9ed6bf");
    QString track=stuck?"<b>已完成</b>　":"<b>安全序列</b> &nbsp; ";
    for(int i=0;i<processCount_->value();++i){
        if(i)track+=" → ";
        track+=i<sequence.size()?QString("<span style='background:#293831;color:#9ed6bf;font-size:18px'> %1 </span>").arg(sequence[i]):QString("<span style='color:#aeb2b5;font-size:18px'> [ %1 ] </span>").arg(i+1);
    }
    sequence_->setText(track);
    QStringList tokens;
    if(current&&current->canFinish&&phase>=3){
        for(int j=0;j<resourceCount_->value();++j){
            int quantity=phase==3?result_.need[current->processId][j]:input_.max[current->processId][j];
            if(quantity)tokens<<QString("R%1 × %2").arg(j).arg(quantity);
        }
    }
    flow_->display(current?current->processId:-1,phase,current&&current->canFinish,tokens);
    const bool compact=resourceCount_->value()>4 && std::any_of(gauges_.begin(),gauges_.end(),
        [](const QProgressBar* bar){return bar->maximum()>=1000;});
    const QString separator=compact?"<br>/ ":" / ";
    for(int j=0;j<resourceCount_->value();++j){
        int total=input_.available[j];for(const auto& row:input_.allocation)total+=row[j];
        // Avoid numerical labels disagreeing with an interpolated gauge.
        gauges_[j]->setValue(pool[j]);
        auto* caption=gauges_[j]->parentWidget()->findChild<QLabel*>();
        caption->setText(QString("R%1<br><b style='color:#9ed6bf'>%2</b>%3%4")
                         .arg(j).arg(pool[j]).arg(separator).arg(total));
        gauges_[j]->setAccessibleName(QString("R%1 可用 %2 总量 %3").arg(j).arg(pool[j]).arg(total));
    }
    for(int i=0;i<processCount_->value();++i){
        const bool active=current&&current->processId==i;
        const bool borrowed=active&&phase==3&&current->canFinish;
        const bool blocked=(!done[i]&&stuck)||(active&&phase>=2&&!current->canFinish);
        const QString color=blocked?"#eab880":done[i]?"#a3d4aa":active?"#a2c3df":"#c5c8ca";
        QString state=done[i]?"已模拟完成":stuck?"无法继续":active?(phase==1?"选中":phase==2?"比较资源":borrowed?"已借入资源 · 执行中":"资源不足 · 跳过"):"等待检查";
        states_[i]->setText(QString("<b style='color:%1;font-size:17px'>P%2</b> &nbsp; <span style='color:%1'>%3</span>").arg(color).arg(i).arg(state));
        QString text;
        for(int j=0;j<resourceCount_->value();++j){
            const int need=(done[i]||borrowed)?0:result_.need[i][j];
            const int held=done[i]?0:borrowed?input_.max[i][j]:input_.allocation[i][j];
            if(j)text+="<br>";
            text+=QString("<span style='color:#c5c8ca'>R%1</span> &nbsp; 还需 "
                          "<b style='font-size:19px;color:#e5e6e4'>%2</b> &nbsp; &nbsp; "
                          "<span style='color:#aeb2b5'>持有 %3 &nbsp; / &nbsp; 最大 %4</span>").arg(j).arg(need).arg(held).arg(input_.max[i][j]);
            if(!done[i]&&!borrowed&&((active&&phase>=2)||stuck)){
                int available=stuck?pool[j]:current->workBefore[j];
                int gap=result_.need[i][j]-available;
                text+=QString("<br><span style='color:%1'>需要 %2 / 可用 %3 · %4</span>").arg(gap>0?"#eab880":"#a3d4aa").arg(result_.need[i][j]).arg(available).arg(gap>0?QString("缺 %1").arg(gap):"满足");
            }
        }
        texts_[i]->setText(text);
        auto* frame=texts_[i]->parentWidget();
        frame->setStyleSheet(QString("QFrame#card{border:1px solid %1;border-radius:5px;background:%2;}")
            .arg(active||blocked?color:done[i]?"#3b483f":"#393b3f",
                 blocked?"#352e26":active?"#253039":done[i]?"#202c26":"#222427"));
    }
    cards_->activate();
    if(current){
        auto* frame=texts_[current->processId]->parentWidget();
        cardScroll_->ensureWidgetVisible(frame,0,4);
    }else{
        cardScroll_->verticalScrollBar()->setValue(0);
    }
    if(!current){message_->setText("每完成一个进程，就将它加入安全序列。点击下一步开始检查。");return;}
    QString explanation;
    if(phase==1)explanation="选中一个未完成进程，准备检查。";
    else if(phase==2)explanation="逐项比较 Need 与 Work；每一种资源都足够才能继续。";
    else if(!current->canFinish)explanation="资源不足，本次跳过；资源池保持不变。";
    else if(phase==3)explanation="借出 Need，资源池暂时减少；进程获得其最大需求量后模拟执行。";
    else explanation="进程完成，归还 Allocation + Need；资源池相对检查前净增加原 Allocation。";
    message_->setText(QString("检查 P%1 · 阶段 %2 / 4：%3").arg(current->processId).arg(phase).arg(explanation));
}
void BankerWidget::showExampleStep(int step){example_->setCurrentIndex(0);loadExample();replay_->seek(step*4);}
bool BankerWidget::smokeTest(){
    showExampleStep(0);if(!replay_->smokeTest())return false;
    if(status_->text().contains("SAFE")||sequence_->text().contains("P1"))return false;
    // P0 is skipped; P1 borrows [1,2,2] then returns [3,2,2].
    replay_->seek(6);if(gauges_[0]->value()!=3||!texts_[1]->text().contains("满足"))return false;
    replay_->seek(7);if(gauges_[0]->value()!=2||gauges_[1]->value()!=1||gauges_[2]->value()!=0||sequence_->text().contains("P1"))return false;
    replay_->seek(8);if(gauges_[0]->value()!=5||!sequence_->text().contains("P1")||!states_[1]->text().contains("已模拟完成"))return false;
    replay_->seek(4);if(gauges_[0]->value()!=3||sequence_->text().contains("P1"))return false;
    if(!(gauges_[0]->height()>gauges_[2]->height()&&gauges_[2]->height()>gauges_[1]->height()))return false;
    replay_->seek(int(result_.steps.size())*4);if(!status_->text().startsWith("SAFE")||gauges_[0]->value()!=10)return false;
    example_->setCurrentIndex(1);loadExample();replay_->seek(int(result_.steps.size())*4);
    if(!status_->text().startsWith("UNSAFE")||!texts_[0]->text().contains("缺"))return false;
    example_->setCurrentIndex(2);loadExample();replay_->seek(3);if(gauges_[0]->value()!=3)return false;
    max_->item(0,0)->setText("-1");calculate();if(valid_)return false;
    showExampleStep(0);resourceCount_->setValue(1);processCount_->setValue(1);if(!valid_||texts_.size()!=1||gauges_.size()!=1)return false;
    available_->setText("");calculate();if(valid_)return false;
    showExampleStep(2);return true;
}
