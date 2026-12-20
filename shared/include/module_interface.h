#pragma once
#include <QWidget>

// Shared team contract. Member 1 implements the graph module; other modules
// can implement this interface without changing the application shell.
class ModuleInterface {
public:
    virtual ~ModuleInterface() = default;
    virtual bool initialize() = 0;
    virtual void start() = 0;
    virtual void stop() = 0;
    virtual QWidget* getPanel() = 0;
    virtual bool isRunning() const = 0;
};
