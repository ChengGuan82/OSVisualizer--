#pragma once
#include <QtWidgets>
#include <functional>
#include <algorithm>
#include <stdexcept>

namespace osvui {
inline QLabel* label(const QString& text, const char* style="muted") {
    auto* widget=new QLabel(text); widget->setObjectName(style); widget->setWordWrap(true); return widget;
}
inline QPushButton* button(const QString& text) { auto* b=new QPushButton(text); b->setCursor(Qt::PointingHandCursor); return b; }
inline QFrame* card(QVBoxLayout*& layout) {
    auto* frame=new QFrame; frame->setObjectName("card"); layout=new QVBoxLayout(frame);
    layout->setContentsMargins(18,14,18,14); layout->setSpacing(10); return frame;
}
inline QTableWidget* table(const QStringList& headers, bool editable=false) {
    auto* t=new QTableWidget(0,headers.size()); t->setHorizontalHeaderLabels(headers);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    t->verticalHeader()->hide(); t->setAlternatingRowColors(true);
    if(!editable)t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    return t;
}
inline void cell(QTableWidget* t,int r,int c,const QString& text) {
    auto* item=new QTableWidgetItem(text); item->setTextAlignment(Qt::AlignCenter); t->setItem(r,c,item);
}
inline QString vectorText(const std::vector<int>& values, const QString& prefix={}) {
    QStringList parts; for(int value:values)parts<<prefix+QString::number(value); return parts.join("  ");
}
inline int integer(const QString& text) {
    bool ok=false; int value=text.trimmed().toInt(&ok);
    if(!ok)throw std::invalid_argument("请输入有效整数，不能留空或包含文字");
    return value;
}
inline std::vector<int> numbers(const QString& text) {
    std::vector<int> values;
    for(const auto& token:text.split(QRegularExpression("[\\s,，;；]+"),Qt::SkipEmptyParts))values.push_back(integer(token));
    return values;
}
inline QWidget* scrollPage(QWidget* page) {
    auto* scroll=new QScrollArea; scroll->setWidgetResizable(true); scroll->setWidget(page); return scroll;
}
// One playback control for all four labs. The lab owns the immutable trace.
class ReplayBar final : public QWidget {
public:
    std::function<void(int)> changed;
    std::function<void(bool)> playingChanged;
    std::function<void(double)> speedChanged;
    std::function<void()> toggleFocus;
    explicit ReplayBar(QWidget* parent=nullptr):QWidget(parent) {
        auto* root=new QVBoxLayout(this);
        root->setContentsMargins(0,0,0,0);
        auto* codeRow=new QHBoxLayout;
        code_=label("","code");
        code_->setTextFormat(Qt::RichText);
        expand_=button("展开伪代码");
        expand_->setCheckable(true);
        codeRow->addWidget(code_,1);
        codeRow->addWidget(expand_);
        root->addLayout(codeRow);
        connect(expand_,&QPushButton::toggled,this,[this](bool expanded){
            expand_->setText(expanded?"收起伪代码":"展开伪代码");
            renderCode();
        });
        auto* row=new QHBoxLayout;
        root->addLayout(row);
        auto* reset=button("重置");
        previous_=button("← 上一步"); play_=button("自动播放"); next_=button("下一步 →");
        play_->setObjectName("primary");
        slider_=new QSlider(Qt::Horizontal);
        position_=new QLabel;
        speed_=new QComboBox;
        speed_->setAccessibleName("播放倍速");
        for(double rate : {0.25,0.5,1.0,2.0,4.0}) speed_->addItem(QString::number(rate)+"×",rate);
        speed_->setCurrentIndex(2);
        focus_=button("全屏");
        focus_->setToolTip("F11 切换演示模式，Esc 退出");
        row->addWidget(reset);row->addWidget(previous_);row->addWidget(play_);row->addWidget(next_);
        row->addWidget(slider_,1);row->addWidget(position_);row->addWidget(speed_);row->addWidget(focus_);
        timer_.setInterval(800);
        connect(speed_,&QComboBox::currentIndexChanged,this,[this]{
            timer_.setInterval(qRound(800/rate()));
            if(speedChanged)speedChanged(rate());
        });
        connect(focus_,&QPushButton::clicked,this,[this]{if(toggleFocus)toggleFocus();});
        connect(reset,&QPushButton::clicked,this,[this]{seek(0);});
        connect(previous_,&QPushButton::clicked,this,[this]{seek(current_-1);});
        connect(next_,&QPushButton::clicked,this,[this]{seek(current_+1);});
        connect(slider_,&QSlider::sliderPressed,this,[this]{stop();});
        connect(slider_,&QSlider::valueChanged,this,[this](int v){seek(v);});
        connect(play_,&QPushButton::clicked,this,[this]{
            if(timer_.isActive()){stop();return;}
            if(!count_)return;
            if(current_==count_)seek(0);
            timer_.start();play_->setText("暂停");
            if(playingChanged)playingChanged(true);
        });
        connect(&timer_,&QTimer::timeout,this,[this]{updateIndex(current_+1);});
        setCount(0);
    }
    void setFocusMode(bool flag){focus_->setText(flag?"退出全屏":"全屏");}
    double rate()const{return speed_->currentData().toDouble();}
    void showCode(const QStringList& lines,int active){lines_=lines;active_=active;renderCode();}
    void setCount(int n) {
        stop();count_=n;
        if(!n)showCode({},-1);
        updateIndex(0);
    }
    void seek(int index){stop();updateIndex(index);}
    void stop(){
        bool active=timer_.isActive();timer_.stop();play_->setText("自动播放");
        if(active&&playingChanged)playingChanged(false);
    }
    int current()const{return current_;}
    int activeLine()const{return active_;}
    bool available()const{return count_>0;}
    bool smokeTest(){
        if(count_<2)return false;
        expand_->click();
        if(!expand_->isChecked()||!code_->text().contains("<br>"))return false;
        expand_->click();
        seek(0);next_->click();if(current_!=1)return false;
        previous_->click();if(current_!=0)return false;
        play_->click();if(!timer_.isActive())return false;
        speed_->setCurrentIndex(4);
        if(timer_.interval()!=200||!timer_.isActive())return false;
        QMetaObject::invokeMethod(&timer_,"timeout",Qt::DirectConnection);
        if(current_!=1)return false;
        slider_->setValue(2);if(current_!=2||timer_.isActive())return false;
        speed_->setCurrentIndex(2);
        seek(0);return true;
    }
protected:
    void hideEvent(QHideEvent* event)override{stop();QWidget::hideEvent(event);}
private:
    void renderCode(){
        QStringList text;
        for(int i=0;i<lines_.size();++i){
            if(i!=active_&&!expand_->isChecked())continue;
            text << QString("<span style='color:%1'>%2 %3 &nbsp; %4</span>")
                .arg(i==active_?"#afe1c9":"#b6babd",i==active_?"&gt;":"&nbsp;&nbsp;")
                .arg(i+1,2,10,QChar('0')).arg(lines_[i].toHtmlEscaped());
        }
        code_->setText(text.join("<br>"));
        expand_->setEnabled(!lines_.isEmpty());
    }
    void updateIndex(int value){
        current_=std::clamp(value,0,count_);
        {QSignalBlocker blocker(slider_);slider_->setRange(0,count_);slider_->setValue(current_);}
        previous_->setEnabled(current_>0);next_->setEnabled(current_<count_);play_->setEnabled(count_>0);slider_->setEnabled(count_>0);
        position_->setText(QString("%1 / %2 步").arg(current_).arg(count_));
        if(current_==count_)stop();
        if(changed)changed(current_);
    }
    int current_=0,count_=0,active_=-1;
    QTimer timer_;
    QStringList lines_;
    QPushButton *previous_,*play_,*next_,*expand_,*focus_;
    QComboBox* speed_;
    QSlider* slider_;
    QLabel *position_,*code_;
};
}
