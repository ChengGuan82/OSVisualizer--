#include "ui/DiskSchedulerWidget.h"
#include <QPainter>
#include "ui/DiskPlatterWidget.h"
#include <QPaintEvent>
#include <cmath>
using namespace osvui;

class DiskPathChart final : public QWidget {
public:
    void display(const osv::DiskInput& input,const osv::DiskResult& result,int step){
        input_=input;result_=result;step_=step;setMinimumHeight(std::max(210,80+int(result.moves.size()+1)*30));update();
    }
protected:
    void paintEvent(QPaintEvent* event)override{
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        auto x=[&](int track){return 68.0+double(track)*(width()-160)/std::max(1,input_.maxTrack);};
        p.setPen(QColor("#858f96"));
        for(int k=0;k<=4;++k){int track=int(static_cast<long long>(input_.maxTrack)*k/4);double at=x(track);p.drawLine(QPointF(at,30),QPointF(at,height()-12));p.drawText(QRectF(at-30,4,60,20),Qt::AlignCenter,QString::number(track));}
        p.setPen(QColor("#e5e6e4"));p.drawText(4,51,"起点");
        p.setBrush(QColor("#9ed6bf"));p.drawEllipse(QPointF(x(input_.head),45),5,5);
        p.drawText(QPointF(x(input_.head)+9,49),QString::number(input_.head));
        for(int i=0;i<int(result_.moves.size());++i){
            const auto& m=result_.moves[i];QPointF a(x(m.from),45+i*30),b(x(m.to),75+i*30);
            if(b.y()<event->rect().top()||a.y()>event->rect().bottom())continue;
            bool active=i<step_;QColor color=active?(m.kind==osv::DiskMoveKind::Request?QColor("#9ed6bf"):QColor("#eab880")):QColor("#4b5054");
            p.setPen(QPen(color,active?2.5:1,m.kind==osv::DiskMoveKind::Wrap?Qt::DashLine:Qt::SolidLine));p.drawLine(a,b);
            QPointF v=b-a;double length=std::hypot(v.x(),v.y());QPointF u=v/length,normal(-u.y(),u.x());
            p.setPen(Qt::NoPen);p.setBrush(color);p.drawPolygon(QPolygonF{b,b-u*8+normal*4,b-u*8-normal*4});p.drawEllipse(b,3,3);
            p.setPen(active?QColor("#e5e6e4"):QColor("#aeb2b5"));p.drawText(QPointF(4,b.y()+4),QString::number(i+1));
            QString suffix=m.kind==osv::DiskMoveKind::Request?"":m.kind==osv::DiskMoveKind::Boundary?" 边界":" 回绕";
            p.drawText(QPointF(b.x()+8,b.y()+4),QString::number(m.to)+suffix);
        }
    }
private:
    osv::DiskInput input_;osv::DiskResult result_;int step_=0;
};

DiskSchedulerWidget::DiskSchedulerWidget(QWidget* parent):QWidget(parent){
    // Migrate exp/OS-exp7/GUI/DiskScheduler.cpp's input → strategy → result flow.
    // Replace hidden random requests and QString algorithm results with editable
    // requests and pure-C++ trace objects shared by the path, table and comparison.
    auto* root=new QVBoxLayout(this);root->setContentsMargins(24,18,24,18);root->setSpacing(9);
    root->addWidget(label("磁盘调度","title"));
    QVBoxLayout* inputs;auto* settings=card(inputs);settings->setProperty("parameters",true);root->addWidget(settings);auto* row=new QHBoxLayout;
    head_=new QSpinBox;head_->setRange(0,1000000);maximum_=new QSpinBox;maximum_->setRange(1,1000000);
    algorithm_=new QComboBox;algorithm_->addItems({"FCFS","SSTF","SCAN","C-SCAN"});
    direction_=new QComboBox;direction_->addItems({"向右 / 增大","向左 / 减小"});
    row->addWidget(label("磁头"));row->addWidget(head_);row->addWidget(label("最大磁道号"));row->addWidget(maximum_);
    row->addWidget(algorithm_);row->addWidget(direction_);auto* load=button("载入示例");row->addWidget(load);inputs->addLayout(row);
    requests_=new QLineEdit;requests_->setPlaceholderText("磁道请求，空格或逗号分隔；留空表示无请求");inputs->addWidget(requests_);
    status_=new Metrics({"当前磁头","已移动","全程移动","每请求平均"});root->addWidget(status_);message_=label("");root->addWidget(message_);
    QVBoxLayout* visual;root->addWidget(card(visual),1);
    auto* split=new QHBoxLayout;auto* scroll=new QScrollArea;pathScroll_=scroll;scroll->setWidgetResizable(true);scroll->setMinimumHeight(290);scroll->setMaximumHeight(400);
    chart_=new DiskPathChart;scroll->setWidget(chart_);auto* tabs=new QTabWidget;platter_=new DiskPlatterWidget;tabs->addTab(platter_,"盘片与磁头");tabs->addTab(scroll,"磁道路径");split->addWidget(tabs,3);
    moves_=table({"步骤","起点 → 终点","距离","类型"});moves_->verticalHeader()->setDefaultSectionSize(28);moves_->setMinimumHeight(290);moves_->setMaximumHeight(360);split->addWidget(moves_,2);visual->addLayout(split);
    replay_=new ReplayBar;visual->addWidget(replay_);sequence_=label("");visual->addWidget(sequence_);
    visual->addWidget(label("点击表格可跳转。绿色表示请求，橙色表示边界或回绕。盘片仅作示意，移动量不含旋转延迟。"));
    QVBoxLayout* compare;root->addWidget(card(compare));compare->addWidget(label("策略对比","section"));
    comparison_=table({"算法","总移动量","每请求平均移动量"});comparison_->setFixedHeight(166);compare->addWidget(comparison_);
    refresh_.setSingleShot(true);refresh_.setInterval(350);connect(&refresh_,&QTimer::timeout,this,[this]{calculate();});
    connect(requests_,&QLineEdit::textChanged,this,[this]{invalidate();refresh_.start();});
    for(auto* spin:{head_,maximum_})connect(spin,&QSpinBox::valueChanged,this,[this]{calculate();});
    connect(algorithm_,&QComboBox::currentIndexChanged,this,[this](int i){direction_->setEnabled(i>=2);calculate();});
    connect(direction_,&QComboBox::currentIndexChanged,this,[this]{calculate();});
    connect(load,&QPushButton::clicked,this,[this]{loadExample();});
    connect(moves_,&QTableWidget::cellClicked,this,[this](int row,int){replay_->seek(row+1);});
    replay_->speedChanged=[this](double rate){platter_->setRate(rate);};
    replay_->changed=[this](int step){render(step);};replay_->playingChanged=[this](bool playing){platter_->setPlaying(playing);};loadExample();
}
void DiskSchedulerWidget::loadExample(){
    QSignalBlocker a(head_),b(maximum_),c(requests_),d(direction_);
    maximum_->setValue(199);head_->setValue(53);requests_->setText("98 183 37 122 14 124 65 67");direction_->setCurrentIndex(0);
    direction_->setEnabled(algorithm_->currentIndex()>=2);calculate();
}
void DiskSchedulerWidget::invalidate(){
    valid_=false;result_={};replay_->setCount(0);moves_->setRowCount(0);comparison_->setRowCount(0);chart_->display({}, {},0);platter_->display({}, {},0);
    status_->display();message_->setText("修改后自动重新计算，旧结果已清除。");sequence_->clear();
}
void DiskSchedulerWidget::calculate(){
    refresh_.stop();invalidate();
    try{
        input_={head_->value(),maximum_->value(),numbers(requests_->text()),direction_->currentIndex()==0?osv::Direction::Right:osv::Direction::Left};
        result_=osv::StandardDiskScheduler(static_cast<osv::DiskStrategy>(algorithm_->currentIndex())).run(input_);valid_=true;
        comparison_->setRowCount(4);for(int a=0;a<4;++a){
            auto r=osv::StandardDiskScheduler(static_cast<osv::DiskStrategy>(a)).run(input_);
            cell(comparison_,a,0,algorithm_->itemText(a));cell(comparison_,a,1,QString::number(r.totalMovement));cell(comparison_,a,2,QString::number(r.averageMovement,'f',2));
        }
        moves_->setRowCount(int(result_.moves.size()));for(int i=0;i<int(result_.moves.size());++i){const auto& m=result_.moves[i];
            cell(moves_,i,0,QString::number(i+1));cell(moves_,i,1,QString("%1 → %2").arg(m.from).arg(m.to));cell(moves_,i,2,QString::number(m.distance));
            cell(moves_,i,3,m.kind==osv::DiskMoveKind::Request?"请求":m.kind==osv::DiskMoveKind::Boundary?"边界":"回绕");
        }replay_->setCount(int(result_.moves.size()));
    }catch(const std::exception& e){message_->setText(QString::fromUtf8(e.what()));}
}
void DiskSchedulerWidget::render(int step){
    if(!valid_)return;
    const QStringList rules={"按输入顺序服务下一请求","服务距磁头最近的请求","沿当前方向依次服务请求","沿固定方向依次服务请求"};
    QStringList lines={"head ← 初始磁头，distance ← 0", rules[algorithm_->currentIndex()]};
    if(algorithm_->currentIndex()>=2)lines<<"移至当前方向的物理边界";
    if(algorithm_->currentIndex()==3)lines<<"回绕至另一端，计入移动量";
    for(int i=1;i<lines.size();++i)lines[i]+="   ·   distance += |to − head|, head ← to";
    int line=0;
    if(step){
        auto kind=result_.moves[step-1].kind;
        line=kind==osv::DiskMoveKind::Request?1:kind==osv::DiskMoveKind::Boundary?2:3;
    }
    replay_->showCode(lines,line);
    int distance=0;for(int i=0;i<step;++i)distance+=result_.moves[i].distance;
    chart_->display(input_,result_,step);platter_->display(input_,result_,step);
    pathScroll_->ensureVisible(0,45+step*30,0,35);
    status_->display({QString::number(step?result_.moves[step-1].to:input_.head),
        QString::number(distance), QString::number(result_.totalMovement), QString::number(result_.averageMovement,'f',2)});
    sequence_->setText("完整服务顺序（不含边界与回绕点）："+(result_.sequence.empty()?QString("无请求"):vectorText(result_.sequence)));
    const QStringList hints = {
        "按输入顺序访问磁道。重复请求分别处理。",
        "每次选择距离最近的磁道，距离相同时按输入顺序访问。",
        "沿当前方向访问请求，到达磁道边界后反向。",
        "沿同一方向访问请求，回绕到另一端的距离也计入总移动量。"
    };
    message_->setText(input_.requests.empty() ? "没有请求，磁头保持原位。" : hints.at(algorithm_->currentIndex()));
    moves_->clearSelection();if(step){moves_->selectRow(step-1);moves_->scrollToItem(moves_->item(step-1,0));}
}
void DiskSchedulerWidget::showExampleStep(int step){algorithm_->setCurrentIndex(3);loadExample();replay_->seek(step);platter_->settle();}
bool DiskSchedulerWidget::smokeTest(){
    loadExample();if(!replay_->smokeTest())return false;
    for(int a=0;a<4;++a){algorithm_->setCurrentIndex(a);loadExample();if(!valid_||result_.sequence.size()!=8||comparison_->rowCount()!=4)return false;}
    if(result_.totalMovement!=382)return false;
    if(comparison_->item(0,1)->text()!="640"||comparison_->item(1,1)->text()!="236")return false;
    replay_->seek(2);if(replay_->current()!=2)return false;for(int i=0;i<=int(result_.moves.size());++i){replay_->seek(i);if(platter_->targetTrack()!=(i?result_.moves[i-1].to:input_.head))return false;}
    direction_->setCurrentIndex(1);if(result_.totalMovement!=386)return false;
    requests_->setText("");calculate();if(!valid_||result_.totalMovement!=0||!result_.moves.empty())return false;
    requests_->setText("200");calculate();if(valid_||comparison_->rowCount()!=0)return false;
    showExampleStep(7);return true;
}
