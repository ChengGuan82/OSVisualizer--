#pragma once
#include <QtWidgets>

// A schematic transfer lane. Each token is a resource quantity, not one unit.
class BankerFlow final : public QWidget {
public:
    BankerFlow() {
        setMinimumHeight(94);
        motion_.setDuration(650);
        motion_.setStartValue(0.0);motion_.setEndValue(1.0);
        motion_.setEasingCurve(QEasingCurve::InOutCubic);
        connect(&motion_, &QVariantAnimation::valueChanged, this,
                [this](const QVariant& value){progress_=value.toReal();update();});
    }
    void setRate(double rate){motion_.setDuration(qRound(650/rate));}
    void settle(){motion_.stop();progress_=1;update();}
    void clear(){motion_.stop();tokens_.clear();process_=-1;update();}
    void display(int process, int phase, bool possible, const QStringList& tokens) {
        motion_.stop();process_=process;phase_=phase;possible_=possible;
        tokens_=tokens;progress_=0;
        setMinimumHeight(std::max(94,30+int(tokens.size())*21));
        if(possible && phase>=3)motion_.start();
        update();
    }
protected:
    void hideEvent(QHideEvent* event) override {motion_.stop();QWidget::hideEvent(event);}
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        const QRectF pool(0,6,86,height()-12), process(width()-86,6,86,height()-12);
        p.setPen(Qt::NoPen);p.setBrush(QColor("#293831"));p.drawRoundedRect(pool,5,5);
        p.setBrush(QColor("#34383d"));p.drawRoundedRect(process,5,5);
        p.setPen(QColor("#e5e6e4"));p.drawText(pool,Qt::AlignCenter,"系统资源池");
        p.drawText(process,Qt::AlignCenter,process_<0?"等待进程":QString("P%1").arg(process_));
        const qreal left=96,right=width()-96;
        if(process_<0){
            const QStringList phases={"选中","比较","借出","归还"};
            const qreal gap=(right-left)/phases.size();
            const qreal y=height()/2.0-9;
            p.setPen(QPen(QColor("#4b5054"),2));
            p.drawLine(QPointF(left,y),QPointF(right,y));
            for(int i=0;i<phases.size();++i){
                const qreal x=left+(i+0.5)*gap;
                p.setBrush(QColor("#293831"));
                p.setPen(QColor("#858f96"));
                p.drawEllipse(QPointF(x,y),12,12);
                p.setPen(QColor("#e5e6e4"));
                p.drawText(QRectF(x-12,y-12,24,24),Qt::AlignCenter,QString::number(i+1));
                p.drawText(QRectF(x-gap/2,y+16,gap,22),Qt::AlignCenter,phases[i]);
            }
            return;
        }
        if(!possible_ || phase_<3){
            p.drawText(QRectF(left,0,right-left,height()),Qt::AlignCenter,
                phase_==1?"选中进程":phase_==2?"比较剩余需求与可用资源":"资源不足 · 跳过，资源池不变");return;
        }
        p.drawText(QRectF(left,0,right-left,24),Qt::AlignCenter,phase_==3?"借出剩余所需资源 →":"← 归还全部持有资源");
        if(tokens_.isEmpty()){p.drawText(QRectF(left,24,right-left,height()-24),Qt::AlignCenter,"本阶段转移量为 0");return;}
        for(int j=0;j<tokens_.size();++j){
            qreal y=34+j*21;
            p.setPen(QPen(QColor("#4b5054"),2));p.drawLine(QPointF(left,y),QPointF(right,y));
            const qreal t=phase_==3?progress_:1-progress_;
            const qreal x=left+(right-left-128)*t;
            QRectF badge(x,y-10,128,19);p.setPen(Qt::NoPen);p.setBrush(QColor("#9ed6bf"));p.drawRoundedRect(badge,6,6);
            p.setPen(QColor("#161a1b"));p.drawText(badge,Qt::AlignCenter,tokens_[j]);
        }
    }
private:
    QVariantAnimation motion_;
    QStringList tokens_;
    int process_=-1,phase_=0;
    bool possible_=false;
    qreal progress_=0;
};
