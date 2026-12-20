#pragma once
#include <QString>
#include <string>
#include <vector>
namespace ds::graph {
class FifoManager {
public:
    FifoManager();
    ~FifoManager();
    bool initialize(QString& error);
    // Returns an empty string when every subscriber FIFO received the line, otherwise a description of what was not delivered.
    std::string publish(const std::string& event,const std::string& payloadJson="{}");
    void shutdown();
    QString eventsPath() const;
private:
    struct Fifo { std::string path; int fd{-1}; bool created{false}; };
    bool prepare(Fifo& fifo,QString& error);
    int writeLine(Fifo& fifo,const std::string& line);  // 1 delivered, 0 no reader, -1 too large / timed out
    std::vector<Fifo> fifos_;
};
}
