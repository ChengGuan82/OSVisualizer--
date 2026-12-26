#pragma once
#include "ui/SimulationUi.h"
#include "ui/Charts.h"
#include "core/Algorithms.h"

namespace osvui {
// The same PID keeps its colour as it moves between lanes.
class QueueView final : public QWidget {
    struct Chip { int pid; QRectF box; };
    QVector<Chip> chips_;
    QHash<int,QRectF> origin_;
    QVariantAnimation slide_;
    QStringList titles_;
    int time_=0;
    double t_=1;
public:
    QueueView(){
        setMinimumHeight(160);
        slide_.setStartValue(0.);slide_.setEndValue(1.);
        slide_.setEasingCurve(QEasingCurve::OutCubic);
        connect(&slide_,&QVariantAnimation::valueChanged,this,[this](const QVariant& v){
            t_=v.toDouble();update();
        });
    }
    void display(const osv::CpuEvent& e,const std::vector<int>& done,int total,double rate,bool animate){
        slide_.stop();
        origin_.clear();
        const int widthPerChip=60;
        for(const auto& chip:chips_)origin_[chip.pid]=chip.box;
        chips_.clear();
        time_=e.time;
        titles_=QStringList{QString("就绪队列  %1").arg(e.ready.size()),"CPU",QString("已完成  %1 / %2").arg(e.completed).arg(total)};
        auto lane=[&](int row,const std::vector<int>& pids){
            int x=134;
            for(int pid:pids){
                int w=std::max(widthPerChip,fontMetrics().horizontalAdvance("P"+QString::number(pid))+24);
                chips_.push_back({pid,QRectF(x,10+row*52,w,33)});
                x+=w+9;
            }
            return x;
        };
        int right=lane(0,e.ready);
        if(e.running>=0)lane(1,{e.running});
        right=std::max(right,lane(2,done));
        titles_<< (e.running>=0?QString("剩余运行时间  %1").arg(e.remaining):"空闲");
        setMinimumWidth(std::max(500,right+12));
        t_=1;
        if(animate&&isVisible()){slide_.setDuration(qRound(410/rate));t_=0;slide_.start();}
        update();
    }
    void settle(){slide_.stop();t_=1;update();}
protected:
    void hideEvent(QHideEvent* event) override {settle();QWidget::hideEvent(event);}
    void paintEvent(QPaintEvent* event)override{
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(rect(),QColor("#1b1d1f"));
        if(titles_.isEmpty())return;
        for(int i=0;i<3;++i){
            if(i==1)p.fillRect(0,52,width(),52,QColor("#293831"));
            p.setPen(QColor(i==1?"#9ed6bf":"#c5c8ca"));
            p.drawText(QRect(14,i*52,120,52),Qt::AlignLeft|Qt::AlignVCenter,titles_[i]);
        }
        p.drawText(QRect(265,52,180,52),Qt::AlignVCenter,titles_.last());
        for(const auto& chip:chips_){
            auto from=origin_.value(chip.pid,chip.box.translated(-20,0));
            auto r=chip.box.translated((from.topLeft()-chip.box.topLeft())*(1-t_));
            if(!r.intersects(event->rect()))continue;
            const QColor accent=processColor(chip.pid);
            p.setPen(Qt::NoPen);
            p.setBrush(accent);
            p.drawRoundedRect(r,3,3);
            p.setPen(QColor("#121719"));
            p.drawText(r,Qt::AlignCenter,"P"+QString::number(chip.pid));
        }
        p.setPen(QColor("#9ed6bf"));
        p.drawText(QRect(width()-130,52,112,52),Qt::AlignVCenter|Qt::AlignRight,QString("t = %1").arg(time_));
    }
};
}
