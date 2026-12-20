#pragma once
// Small presentation-only helpers shared by the Graph, Banker and Recovery pages.
// They build styled widgets (cards, tabs, step guides, status pills) and contain no module logic.
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPaintEvent>
#include <QStringList>
#include <QStyle>
#include <QTabBar>
#include <QTabWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <QVariant>

namespace ds::ui {

// Status label whose colour follows its text (good / info / warn / danger). Callers only use setText().
class StatusPill final : public QLabel {
public:
    explicit StatusPill(const QString& text, QWidget* parent = nullptr) : QLabel(text, parent) {
        setObjectName("statusPill");
        setProperty("tone", toneFor(text));
        setAlignment(Qt::AlignCenter);
        setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    }

protected:
    void paintEvent(QPaintEvent* event) override {
        if (property("tone").toString() != toneFor(text())) {
            // Restyle after this paint: changing the style inside paintEvent is not allowed.
            QTimer::singleShot(0, this, [this] {
                setProperty("tone", toneFor(this->text()));
                style()->unpolish(this);
                style()->polish(this);
                update();
            });
        }
        QLabel::paintEvent(event);
    }

private:
    static bool has(const QString& text, const QStringList& words) {
        for (const auto& word : words)
            if (text.contains(word)) return true;
        return false;
    }
    static QString toneFor(const QString& raw) {
        const QString t = raw.toUpper();
        if (has(t, {"NO DEADLOCK", "RESOLVED", "GRANTED"})) return "good";
        if (has(t, {"DEADLOCK FOUND", "DEADLOCK RECEIVED", "DEMO INCIDENT", "UNSAFE", "ERROR", "DENIED"})) return "danger";
        if (has(t, {"CHECK ", "MISMATCH", "NOT CHECKED", "CHANGED", "UPDATED", "REQUIRED"})) return "warn";
        if (has(t, {"ANALYZING", "RUNNING", "REPLAY", "IMPORTED", "INCIDENT:"})) return "info";
        return "good";
    }
};

inline QLabel* heading(const QString& text) {
    auto* label = new QLabel(text);
    label->setObjectName("cardTitle");
    return label;
}

inline QLabel* note(const QString& text) {
    auto* label = new QLabel(text);
    label->setObjectName("muted");
    label->setWordWrap(true);
    return label;
}

inline QLabel* fieldLabel(const QString& text) {
    auto* label = new QLabel(text);
    label->setObjectName("fieldLabel");
    return label;
}

// Card with a title and an optional one-line explanation. Add content to the returned layout.
inline QVBoxLayout* card(QFrame*& frame, const QString& title, const QString& description = QString()) {
    frame = new QFrame;
    frame->setObjectName("surfacePanel");
    auto* layout = new QVBoxLayout(frame);
    layout->setContentsMargins(16, 14, 16, 16);
    layout->setSpacing(10);
    layout->addWidget(heading(title));
    if (!description.isEmpty()) layout->addWidget(note(description));
    return layout;
}

// Page title, subtitle and (optionally) a status pill on the right.
inline QHBoxLayout* pageHeader(const QString& title, const QString& subtitle, QLabel* pill = nullptr) {
    auto* row = new QHBoxLayout;
    auto* column = new QVBoxLayout;
    column->setSpacing(4);
    auto* titleLabel = new QLabel(title);
    titleLabel->setObjectName("pageTitle");
    column->addWidget(titleLabel);
    column->addWidget(note(subtitle));
    row->addLayout(column, 1);
    if (pill) row->addWidget(pill, 0, Qt::AlignRight | Qt::AlignVCenter);
    return row;
}

// "1 ... 2 ... 3 ..." strip that tells a first-time user what to do, in order.
inline QFrame* stepGuide(const QStringList& steps) {
    auto* frame = new QFrame;
    frame->setObjectName("stepGuide");
    auto* row = new QHBoxLayout(frame);
    row->setContentsMargins(14, 10, 14, 10);
    row->setSpacing(18);
    for (int i = 0; i < steps.size(); ++i) {
        auto* number = new QLabel(QString::number(i + 1));
        number->setObjectName("stepNumber");
        number->setFixedSize(24, 24);
        number->setAlignment(Qt::AlignCenter);
        auto* text = new QLabel(steps[i]);
        text->setObjectName("stepText");
        text->setWordWrap(true);
        auto* cell = new QHBoxLayout;
        cell->setSpacing(8);
        cell->addWidget(number, 0, Qt::AlignVCenter);
        cell->addWidget(text, 1, Qt::AlignVCenter);
        row->addLayout(cell, 1);
    }
    return frame;
}

// Tabs in the application's shared tab style. Labels are never elided; if a window is too narrow
// for all of them the bar shows scroll arrows instead of overlapping or leaving the screen.
inline QTabWidget* tabs() {
    auto* widget = new QTabWidget;
    widget->setElideMode(Qt::ElideNone);
    widget->setUsesScrollButtons(true);
    widget->tabBar()->setExpanding(false);
    return widget;
}

// Page for a tab widget, with consistent padding.
inline QVBoxLayout* tabPage(QTabWidget* widget, const QString& label) {
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(14, 14, 14, 14);
    layout->setSpacing(12);
    widget->addTab(page, label);
    return layout;
}

}  // namespace ds::ui
