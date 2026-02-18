#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include <string>
#include <functional>
#include <atomic>
#include <thread>
#include <mutex>
#include <vector>

// Callback type for logging messages to the GUI
using LogCallback = std::function<void(const std::string&)>;

// ---------------------------------------------------------------------------
// Bridge: binds a UDP socket, receives datagrams, and forwards them over TCP.
// ---------------------------------------------------------------------------
class Bridge {
public:
    Bridge();
    ~Bridge();

    // Configure endpoints
    void SetUdpEndpoint(const std::string& ip, uint16_t port);
    void SetTcpEndpoint(const std::string& ip, uint16_t port);
    void SetLogCallback(LogCallback cb);

    // Start / stop the bridge
    bool Start();
    void Stop();

    bool IsRunning() const { return m_running.load(); }

private:
    void WorkerThread();
    bool ConnectTcp();
    void CloseTcp();

    // Configuration
    std::string  m_udpIp;
    uint16_t     m_udpPort = 0;
    std::string  m_tcpIp;
    uint16_t     m_tcpPort = 0;

    // Sockets
    SOCKET m_udpSocket = INVALID_SOCKET;
    SOCKET m_tcpSocket = INVALID_SOCKET;
    std::mutex m_tcpMutex;

    // Threading
    std::atomic<bool> m_running{false};
    std::thread       m_worker;

    // Logging
    LogCallback m_log;
    void Log(const std::string& msg);
};
