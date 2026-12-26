#pragma once
#include "core/Banker.h"
#include "ui/SimulationUi.h"
class BankerFlow;
class BankerWidget final : public QWidget {
public:
    explicit BankerWidget(QWidget* parent=nullptr);
    osvui::ReplayBar* playback() const {return replay_;}
    QString summary() const {return valid_?status_->text():QString();}
    bool smokeTest();
    void showExampleStep(int index);
private:
    void resizeMatrices();
    void rebuildVisuals();
    void renderVisuals(int step);
    BankerFlow* flow_;
    QGridLayout* cards_;
    QHBoxLayout* bars_;
    std::vector<QLabel*> texts_;
    std::vector<QProgressBar*> gauges_;
    QScrollArea* cardScroll_;
    std::vector<QLabel*> states_;
    void loadExample();
    void invalidate();
    void calculate();
    void render(int step);
    osv::BankerInput input()const;
    QSpinBox *processCount_,*resourceCount_;
    QLineEdit* available_;
    QComboBox* example_;
    QTableWidget *allocation_,*max_,*need_;
    QLabel *status_,*message_,*sequence_;
    osvui::ReplayBar* replay_;
    QTimer refresh_;
    osv::BankerInput input_;
    osv::BankerResult result_;
    bool valid_=false;
};
