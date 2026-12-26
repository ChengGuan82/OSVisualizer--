#include "ui/Charts.h"
#include <QPainter>
#include <QPaintEvent>
#include <QResizeEvent>
#include <QPainterPath>
#include <map>
#include <cmath>

QColor processColor(int pid) {
    static const QColor colors[] = {"#9ed6bf", "#a2c3df", "#eab880", "#c2addd", "#e19e9a", "#97ced1"};
    return pid < 0 ? QColor("#858f96") : colors[pid % 6];
}
GanttChart::GanttChart(QWidget* parent) : QWidget(parent) {
    setMinimumHeight(130); setAutoFillBackground(true);
    auto colors = palette(); colors.setColor(QPalette::Window, QColor("#1b1d1f")); setPalette(colors);
}
void GanttChart::setResult(const osv::ScheduleResult& result) {
    cursor_=-1;
    slices_ = result.timeline;
    arrivals_ = result.arrivals;
    // Equal-width cells preserve tiny slices; every exact duration is labeled.
    setMinimumWidth(std::max(650, int(slices_.size()) * 96 + 48));
    layoutArrivals();
    update();
}
double GanttChart::timePosition(int time) const {
    const double cell = double(width() - 48) / slices_.size();
    auto it = std::upper_bound(slices_.begin(), slices_.end(), time,
        [](int t, const osv::Slice& s) { return t < s.end; });
    if (it == slices_.end()) return width() - 24;
    return 24 + (std::distance(slices_.begin(), it) + double(time - it->start) / (it->end - it->start)) * cell;
}
int GanttChart::showTime(int time) {
    cursor_=time;
    update();
    return time<0||slices_.empty()?0:qRound(timePosition(time));
}
void GanttChart::layoutArrivals() {
    labels_.clear();
    if (slices_.empty()) { setMinimumHeight(160); return; }
    std::map<int, QStringList> grouped;
    for (const auto& process : arrivals_) grouped[process.arrival] << QString("P%1").arg(process.pid);
    std::vector<double> laneEnds;
    int bottom = 150;
    for (const auto& [time, pids] : grouped) {
        // Split large simultaneous-arrival groups into separate non-overlapping labels.
        for (int start = 0; start < pids.size(); start += 4) {
            QString text = QString("t=%1  %2 到达").arg(time).arg(pids.mid(start, 4).join(" / "));
            double x = timePosition(time);
            double w = fontMetrics().horizontalAdvance(text) + 16;
            double left = std::clamp(x - w / 2, 8.0, std::max(8.0, width() - w - 8));
            size_t lane = 0;
            while (lane < laneEnds.size() && left < laneEnds[lane] + 12) ++lane;
            if (lane == laneEnds.size()) laneEnds.push_back(0);
            laneEnds[lane] = left + w;
            QRectF box(left, 122 + lane * 29, w, 24);
            labels_.push_back({text, x, box});
            bottom = std::max(bottom, int(box.bottom()) + 12);
        }
    }
    setMinimumHeight(bottom);
}
void GanttChart::resizeEvent(QResizeEvent* event) { QWidget::resizeEvent(event); layoutArrivals(); }
void GanttChart::paintEvent(QPaintEvent* event) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QColor("#aeb2b5"));
    if (slices_.empty()) { p.drawText(rect(), Qt::AlignCenter, "运行模拟后，在这里查看执行轨迹"); return; }
    const double cell = double(width() - 48) / slices_.size();
    int first = std::max(0, int((event->rect().left() - 24) / cell));
    int last = std::min(int(slices_.size()), int(event->rect().right() / cell) + 1);
    const double cursorX=cursor_<0?width():timePosition(cursor_);
    for (int i = first; i < last; ++i) {
        const auto& s = slices_[i];
        QRectF r(24 + i * cell, 24, cell - 4, 60);
        if(cursor_>=0 && cursor_<=s.start)break;
        const bool partial=cursor_>=0&&cursor_<s.end;
        if(partial)r.setRight(std::max(r.left()+1,cursorX-1));
        const QColor accent = processColor(s.pid);
        p.setPen(Qt::NoPen);
        p.setBrush(accent);
        p.drawRoundedRect(r,3,3);
        p.setPen(QColor("#121719"));
        if(r.width()>=60)p.drawText(r.adjusted(0, 4, 0, -25), Qt::AlignCenter, s.pid < 0 ? "空闲" : QString("P%1").arg(s.pid));
        if(r.width()>=80)p.drawText(r.adjusted(0, 30, 0, -2), Qt::AlignCenter, QString("Δt = %1").arg((partial?cursor_:s.end) - s.start));
        p.setPen(QColor("#aeb2b5"));
        p.drawText(QRectF(r.x(), 92, cell, 20), Qt::AlignLeft, QString::number(s.start));
    }
    if(cursor_<0||cursor_==slices_.back().end)p.drawText(QRectF(width() - 62, 92, 40, 20), Qt::AlignRight, QString::number(slices_.back().end));
    if(cursor_>=0) {
        const double x=cursorX;
        p.setPen(QPen(QColor("#9ed6bf"),2));
        p.drawLine(QPointF(x,16),QPointF(x,85));
        p.drawText(QRectF(std::clamp(x-40.,0.,width()-80.),0,80,16),Qt::AlignCenter,QString("t=%1").arg(cursor_));
    }
    for (const auto& marker : labels_) {
        if(marker.x>cursorX)continue;
        if (!marker.box.intersects(event->rect()) && (marker.x < event->rect().left() || marker.x > event->rect().right())) continue;
        p.setPen(QPen(QColor("#eab880"), 1, Qt::DashLine));
        p.drawLine(QPointF(marker.x, 85), QPointF(marker.x, marker.box.top()));
        p.setPen(Qt::NoPen); p.setBrush(QColor("#eab880"));
        p.drawPolygon(QPolygonF{QPointF(marker.x, 84), QPointF(marker.x - 4, 91), QPointF(marker.x + 4, 91)});
    }
    for (const auto& marker : labels_) {
        if(marker.x>cursorX)continue;
        if (!marker.box.intersects(event->rect())) continue;
        p.setPen(Qt::NoPen); p.setBrush(QColor("#3b2e25")); p.drawRoundedRect(marker.box, 5, 5);
        p.setPen(QColor("#ffca83")); p.drawText(marker.box, Qt::AlignCenter, marker.text);
    }
}
FrameChart::FrameChart(QWidget* parent) : QWidget(parent) { setMinimumHeight(230); }
void FrameChart::setStep(const osv::PageStep* step, int count, osv::Replacement strategy) {
    active_ = step != nullptr; count_ = count; clock_ = strategy == osv::Replacement::CLOCK; lru_ = strategy == osv::Replacement::LRU;
    setMinimumHeight(clock_ ? (count > 8 ? 335 : 185) : (count > 8 ? 245 : 155));
    if (step) step_ = *step;
    update();
}
void FrameChart::paintEvent(QPaintEvent*) {
    QPainter p(this); p.setRenderHint(QPainter::Antialiasing);
    const int columns = std::min(count_, 8);
    double cell = std::min(clock_ ? 128.0 : 108.0, double(width() - (clock_ ? 64 : 40)) / columns);
    auto frameRect = [&](int i) {
        return QRectF((clock_ ? 32 : 20) + (i % columns) * cell,
                      24 + (i / columns) * (clock_ ? 146 : 106), cell - (clock_ ? 28 : 10), 76);
    };
    p.translate((width() - columns * cell - (clock_ ? 64 : 40)) / 2, 0);
    if (clock_) {
        // Draw behind the frames: numbered slots form one directed cyclic list.
        // Separate the row transition from the outer last-to-first return lane.
        const QColor ringColor("#759e8f");
        const double right = frameRect(columns - 1).right();
        for (int i = 0; i < count_; ++i) {
            const QRectF from = frameRect(i), to = frameRect((i + 1) % count_);
            QPainterPath link(QPointF(from.right(), from.center().y()));
            if (i == count_ - 1) {
                link.lineTo(right + 18, from.center().y());
                link.lineTo(right + 18, 8);
                link.lineTo(10, 8);
                link.lineTo(10, to.center().y());
            } else if ((i + 1) % columns == 0) {
                const double betweenRows = from.top() + 120;
                link.lineTo(right + 8, from.center().y());
                link.lineTo(right + 8, betweenRows);
                link.lineTo(20, betweenRows);
                link.lineTo(20, to.center().y());
            }
            link.lineTo(to.left(), to.center().y());
            p.setPen(QPen(ringColor, 1.6, Qt::DashLine, Qt::RoundCap, Qt::RoundJoin));
            p.setBrush(Qt::NoBrush); p.drawPath(link);
            p.setPen(Qt::NoPen); p.setBrush(ringColor);
            const QPointF tip(to.left() - 2, to.center().y());
            p.drawPolygon(QPolygonF{tip, tip + QPointF(-6, -4), tip + QPointF(-6, 4)});
        }
        p.setPen(QColor("#aeb2b5"));
        p.save(); p.resetTransform();
        const int captionY = count_ > 8 ? 288 : 142;
        p.drawText(QRectF(20, captionY, width() - 40, 24), Qt::AlignLeft | Qt::AlignVCenter,
                   "指针沿虚线循环扫描，最后一个页框连回第一个。");
        p.restore();
    }
    for (int i = 0; i < count_; ++i) {
        QRectF r = frameRect(i);
        bool touched = active_ && i == step_.touchedFrame;
        bool victim = lru_ && active_ && i == step_.nextVictim;
        p.setPen(QPen(victim ? QColor("#eab880") : touched ? QColor("#9ed6bf") : QColor("#4b5054"), touched || victim ? 2 : 1));
        p.setBrush(victim ? QColor("#3b2e25") : touched ? QColor("#293831") : QColor("#34383d")); p.drawRoundedRect(r, 4, 4);
        p.setPen(QColor("#aeb2b5")); p.drawText(r.adjusted(0, 5, 0, -46), Qt::AlignCenter, QString("页框 %1").arg(i + 1));
        QFont f = font(); f.setPixelSize(23); f.setBold(true); p.setFont(f); p.setPen(QColor("#e5e6e4"));
        p.drawText(r.adjusted(0, 24, 0, -13), Qt::AlignCenter, active_ && step_.frames[i] >= 0 ? QString::number(step_.frames[i]) : "—");
        p.setFont(font());
        if (clock_) p.drawText(r.adjusted(0, 57, 0, 0), Qt::AlignCenter, QString("R = %1").arg(active_ ? step_.referenceBits[i] : 0));
        if (clock_ && i == (active_ ? step_.hand : 0)) {
            p.setPen(QColor("#9ed6bf")); p.drawText(r.adjusted(-8, 78, 8, 26), Qt::AlignCenter, "↑ 下次扫描");
        }
        if (lru_) {
            int freeFrame = active_ ? int(std::distance(step_.frames.begin(), std::find(step_.frames.begin(), step_.frames.end(), -1))) : 0;
            if (victim || i == freeFrame) {
                p.setPen(QColor("#eab880"));
                p.drawText(r.adjusted(-8, 78, 8, 26), Qt::AlignCenter, victim ? "↑ 缺页时换出" : "↑ 空闲优先");
            }
        }
    }
}
