#include "graph_service_client.h"
#include "message_protocol.h"
#include <QByteArray>
#include <QJsonDocument>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <utility>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

namespace ds::graph {
namespace {
using Clock = std::chrono::steady_clock;
long long elapsedMs(Clock::time_point start) {
    return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count();
}
void closeFd(int& fd) {
    if (fd >= 0) ::close(fd);
    fd = -1;
}
}

GraphServiceClient::~GraphServiceClient() { stop(); }

bool GraphServiceClient::start(const QString& executablePath, EventCallback callback, QString& error) {
    if (running_) return true;
    stop();  // joins the reader of a worker that ended by itself
    int request[2]{-1, -1}, reply[2]{-1, -1};
    if (pipe2(request, O_CLOEXEC) != 0 || pipe2(reply, O_CLOEXEC) != 0) {
        error = QString("pipe: ") + strerror(errno);
        for (int& fd : request) closeFd(fd);
        for (int& fd : reply) closeFd(fd);
        return false;
    }
    const QByteArray executable = executablePath.toLocal8Bit();
    const pid_t pid = fork();
    if (pid < 0) {
        error = QString("fork: ") + strerror(errno);
        for (int& fd : request) closeFd(fd);
        for (int& fd : reply) closeFd(fd);
        return false;
    }
    if (pid == 0) {
        dup2(request[0], STDIN_FILENO);
        dup2(reply[1], STDOUT_FILENO);
        char option[] = "--service";
        char* const args[] = {const_cast<char*>(executable.constData()), option, nullptr};
        execv(args[0], args);
        _exit(127);
    }
    closeFd(request[0]);
    closeFd(reply[1]);
    requestFd_ = request[1];
    const int flags = fcntl(requestFd_, F_GETFL, 0);
    if (flags >= 0) fcntl(requestFd_, F_SETFL, flags | O_NONBLOCK);  // a stuck worker must never freeze the GUI
    callback_ = std::move(callback);
    stopping_ = false;
    pid_ = pid;
    running_ = true;
    const int replyFd = reply[0];
    reader_ = std::thread([this, replyFd] { readLoop(replyFd); });
    return true;
}

void GraphServiceClient::readLoop(int fd) {
    QByteArray pending;
    char buffer[16384];
    while (true) {
        const ssize_t n = ::read(fd, buffer, sizeof(buffer));
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;  // end of file: the worker has exited
        pending.append(buffer, static_cast<int>(n));
        for (int end = static_cast<int>(pending.indexOf('\n')); end >= 0; end = static_cast<int>(pending.indexOf('\n'))) {
            const QJsonDocument document = QJsonDocument::fromJson(pending.left(end));
            pending.remove(0, end + 1);
            if (document.isObject() && callback_) callback_(document.object());
        }
        if (pending.size() > ds::protocol::MaxMessageBytes) pending.clear();
    }
    ::close(fd);
    running_ = false;

    int status = 0;
    bool reaped = false;
    const auto start = Clock::now();
    while (!reaped) {
        {
            const std::lock_guard<std::mutex> lock(processMutex_);
            const pid_t rc = waitpid(pid_, &status, WNOHANG);
            if (rc == pid_ || (rc < 0 && errno != EINTR)) {
                reaped = true;
                pid_ = -1;
            } else if (elapsedMs(start) > 1000) {
                kill(pid_, SIGKILL);  // only this worker, which has not been reaped yet
            }
        }
        if (!reaped) std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    if (stopping_ || !callback_) return;
    QString detail;
    if (WIFSIGNALED(status)) detail = QString("killed by signal %1").arg(WTERMSIG(status));
    else detail = QString("exit code %1").arg(WEXITSTATUS(status));
    const bool clean = WIFEXITED(status) && WEXITSTATUS(status) == 0;
    const bool missing = WIFEXITED(status) && WEXITSTATUS(status) == 127;
    callback_(QJsonObject{{"event", "service.exited"}, {"detail", detail}, {"unexpected", !clean}, {"restartable", !clean && !missing}});
}

bool GraphServiceClient::submit(const QJsonObject& graph) {
    if (!running_ || requestFd_ < 0) return false;
    const QByteArray line = QJsonDocument(QJsonObject{{"graph", graph}}).toJson(QJsonDocument::Compact) + "\n";
    if (line.size() > ds::protocol::MaxMessageBytes) return false;
    const char* data = line.constData();
    std::size_t left = static_cast<std::size_t>(line.size());
    const auto start = Clock::now();
    while (left > 0) {
        const ssize_t n = ::write(requestFd_, data, left);
        if (n > 0) {
            data += n;
            left -= static_cast<std::size_t>(n);
        } else if (n < 0 && errno == EINTR) {
            continue;
        } else if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK) && elapsedMs(start) < 500) {
            pollfd ready{requestFd_, POLLOUT, 0};
            poll(&ready, 1, 50);
        } else {
            // A half-written line would corrupt the next update, so end this worker; the panel restarts it.
            if (left < static_cast<std::size_t>(line.size())) {
                const std::lock_guard<std::mutex> lock(processMutex_);
                if (pid_ > 1) kill(pid_, SIGKILL);
            }
            return false;
        }
    }
    return true;
}

bool GraphServiceClient::requestSnapshot() {
    const std::lock_guard<std::mutex> lock(processMutex_);
    return running_ && pid_ > 1 && kill(pid_, SIGUSR1) == 0;
}

void GraphServiceClient::stop() {
    stopping_ = true;
    closeFd(requestFd_);  // end of input asks the worker to join its pthreads and exit
    const auto start = Clock::now();
    while (running_ && elapsedMs(start) < 1000) std::this_thread::sleep_for(std::chrono::milliseconds(5));
    if (running_) {
        const std::lock_guard<std::mutex> lock(processMutex_);
        if (pid_ > 1) kill(pid_, SIGKILL);
    }
    if (reader_.joinable()) reader_.join();  // the reader reaps the worker
}
}
