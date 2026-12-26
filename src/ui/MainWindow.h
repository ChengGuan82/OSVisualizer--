#pragma once
#include <QMainWindow>
#include <QTimer>
#include "core/Algorithms.h"
namespace osvui { class Metrics; class ReplayBar; class QueueView; }
class QTableWidget;
class QComboBox;
class QSpinBox;
class QLineEdit;
class QLabel;
class QPushButton;
class QScrollArea;
class QStackedWidget;
class GanttChart;
class FrameChart;
class BankerWidget;
class DiskSchedulerWidget;

class MainWindow final : public QMainWindow {
public:
    MainWindow();
    bool smokeTest(const QString& screenshotDirectory = {});
private:
    QWidget* buildCpu();
    QWidget* buildPages();
    void runCpu();
    void runPages();
    void renderStep();
    void renderCpu(int step);
    void invalidateCpu();
    void invalidatePages();
    void exportCpu();
    void exportPages();
    void setCpuExample();
    std::vector<osv::Process> readProcesses() const;
    QStackedWidget* stack_{};
    BankerWidget* banker_{};
    DiskSchedulerWidget* disk_{};
    QTableWidget *input_{}, *cpuResults_{}, *cpuCompare_{}, *pageHistory_{}, *pageCompare_{};
    QComboBox *cpuAlgorithm_{}, *pageAlgorithm_{};
    QSpinBox *quantum_{}, *frameCount_{};
    QLineEdit* references_{};
    osvui::Metrics *cpuStats_{}, *pageStats_{};
    QLabel *cpuMessage_{}, *pageMessage_{}, *cpuEventText_{};
    QLabel *cpuHelp_{}, *pageHelp_{}, *lruOrder_{};
    QPushButton *cpuExport_{}, *pageExport_{};
    osvui::ReplayBar *cpuReplay_{}, *pageReplay_{};
    osvui::QueueView* queue_{};
    QScrollArea* ganttScroll_{};
    int cpuEventIndex_=0;
    std::vector<osv::CpuEvent> cpuEvents_;
    std::vector<int> finished_;
    bool presentation_=false;
    Qt::WindowStates oldState_{};
    GanttChart* gantt_{};
    FrameChart* frames_{};
    QTimer cpuRefresh_, pageRefresh_;
    osv::ScheduleResult schedule_;
    osv::PageResult pages_;
    int step_ = -1;
};
