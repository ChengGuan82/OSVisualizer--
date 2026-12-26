#pragma once
#include "core/Disk.h"
#include "ui/Metrics.h"
#include "ui/SimulationUi.h"
class DiskPathChart;
class DiskPlatterWidget;
class DiskSchedulerWidget final : public QWidget {
public:
    explicit DiskSchedulerWidget(QWidget* parent=nullptr);
    osvui::ReplayBar* playback() const {return replay_;}
    QString summary() const {
        return valid_?QString("%1   ·   全程移动 %2 个磁道").arg(algorithm_->currentText()).arg(result_.totalMovement):QString();
    }
    bool smokeTest();
    void showExampleStep(int step);
private:
    void loadExample();
    void calculate();
    void invalidate();
    void render(int step);
    QSpinBox *head_,*maximum_;
    QLineEdit* requests_;
    QComboBox *algorithm_,*direction_;
    osvui::Metrics* status_;
    QLabel *message_,*sequence_;
    QTableWidget *comparison_,*moves_;
    DiskPathChart* chart_;
    DiskPlatterWidget* platter_;
    QScrollArea* pathScroll_;
    osvui::ReplayBar* replay_;
    QTimer refresh_;
    osv::DiskInput input_;
    osv::DiskResult result_;
    bool valid_=false;
};
