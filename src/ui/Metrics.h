#pragma once
#include <QtWidgets>

namespace osvui {
class Metrics final : public QFrame {
public:
    explicit Metrics(const QStringList& titles) {
        setObjectName("metrics");
        auto* row = new QHBoxLayout(this);
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(0);
        for (const auto& title : titles) {
            if (!values_.empty()) {
                auto* divider = new QFrame;
                divider->setObjectName("divider");
                divider->setFixedSize(1, 22);
                row->addWidget(divider);
            }
            auto* group = new QHBoxLayout;
            group->setContentsMargins(16, 8, 16, 8);
            auto* name = new QLabel(title);
            name->setObjectName("muted");
            auto* value = new QLabel("—");
            value->setObjectName("metricValue");
            group->addWidget(name);
            group->addStretch();
            group->addWidget(value);
            values_.push_back(value);
            row->addLayout(group, 1);
        }
    }
    void display(const QStringList& data = {}) {
        for (int i=0; i<int(values_.size()); ++i)
            values_[i]->setText(data.value(i, "—"));
    }
private:
    std::vector<QLabel*> values_;
};
}
