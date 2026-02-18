#include "network.h"

#include <sstream>
#include <cstring>

// ---------------------------------------------------------------------------
// Construction / Destruction
// ---------------------------------------------------------------------------
Bridge::Bridge() = default;

Bridge::~Bridge() {
    Stop();
}

// ---------------------------------------------------------------------------
// Configuration
// ---------------------------------------------------------------------------
void Bridge::SetUdpEndpoint(const std::string& ip, uint16_t port) {
    m_udpIp   = ip;
    m_udpPort = port;
}

void Bridge::SetTcpEndpoint(const std::string& ip, uint16_t port) {
    m_tcpIp   = ip;
    m_tcpPort = port;
}

void Bridge::SetLogCallback(LogCallback cb) {
    m_log = std::move(cb);
}

// ---------------------------------------------------------------------------
// Logging helper
// ---------------------------------------------------------------------------
void Bridge::Log(const std::string& msg) {
    if (m_log) m_log(msg);
}

// ---------------------------------------------------------------------------
// TCP helpers
// ---------------------------------------------------------------------------
bool Bridge::ConnectTcp() {
    std::lock_guard<std::mutex> lock(m_tcpMutex);

    if (m_tcpSocket != INVALID_SOCKET) return true;   // already connected

    m_tcpSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (m_tcpSocket == INVALID_SOCKET) {
        Log("[TCP] Failed to create socket, error: " + std::to_string(WSAGetLastError()));
        return false;
    }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port   = htons(m_tcpPort);
    inet_pton(AF_INET, m_tcpIp.c_str(), &addr.sin_addr);

    if (connect(m_tcpSocket, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
        Log("[TCP] Connect to " + m_tcpIp + ":" + std::to_string(m_tcpPort) +
            " failed, error: " + std::to_string(WSAGetLastError()));
        closesocket(m_tcpSocket);
        m_tcpSocket = INVALID_SOCKET;
        return false;
    }

    Log("[TCP] Connected to " + m_tcpIp + ":" + std::to_string(m_tcpPort));
    return true;
}

void Bridge::CloseTcp() {
    std::lock_guard<std::mutex> lock(m_tcpMutex);
    if (m_tcpSocket != INVALID_SOCKET) {
        closesocket(m_tcpSocket);
        m_tcpSocket = INVALID_SOCKET;
    }
}

// ---------------------------------------------------------------------------
// Start / Stop
// ---------------------------------------------------------------------------
bool Bridge::Start() {
    if (m_running.load()) return false;

    // -- Create & bind UDP socket ----------------------------------------
    m_udpSocket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (m_udpSocket == INVALID_SOCKET) {
        Log("[UDP] Failed to create socket, error: " + std::to_string(WSAGetLastError()));
        return false;
    }

    // Set a receive timeout so the blocking recvfrom can be interrupted
    DWORD timeout = 500;  // 500 ms
    setsockopt(m_udpSocket, SOL_SOCKET, SO_RCVTIMEO,
               reinterpret_cast<const char*>(&timeout), sizeof(timeout));

    sockaddr_in udpAddr{};
    udpAddr.sin_family = AF_INET;
    udpAddr.sin_port   = htons(m_udpPort);
    inet_pton(AF_INET, m_udpIp.c_str(), &udpAddr.sin_addr);

    if (bind(m_udpSocket, reinterpret_cast<sockaddr*>(&udpAddr), sizeof(udpAddr)) == SOCKET_ERROR) {
        Log("[UDP] Bind to " + m_udpIp + ":" + std::to_string(m_udpPort) +
            " failed, error: " + std::to_string(WSAGetLastError()));
        closesocket(m_udpSocket);
        m_udpSocket = INVALID_SOCKET;
        return false;
    }

    Log("[UDP] Listening on " + m_udpIp + ":" + std::to_string(m_udpPort));

    // -- Launch worker thread -------------------------------------------
    m_running.store(true);
    m_worker = std::thread(&Bridge::WorkerThread, this);

    return true;
}

void Bridge::Stop() {
    if (!m_running.load()) return;

    m_running.store(false);

    // Close UDP socket to unblock recvfrom quickly
    if (m_udpSocket != INVALID_SOCKET) {
        closesocket(m_udpSocket);
        m_udpSocket = INVALID_SOCKET;
    }

    if (m_worker.joinable()) m_worker.join();

    CloseTcp();
    Log("[Bridge] Stopped.");
}

// ---------------------------------------------------------------------------
// Worker – runs in a background thread
// ---------------------------------------------------------------------------
void Bridge::WorkerThread() {
    constexpr int BUF_SIZE = 65536;
    std::vector<char> buf(BUF_SIZE);

    while (m_running.load()) {
        sockaddr_in senderAddr{};
        int senderLen = sizeof(senderAddr);

        int n = recvfrom(m_udpSocket, buf.data(), BUF_SIZE, 0,
                         reinterpret_cast<sockaddr*>(&senderAddr), &senderLen);

        if (n == SOCKET_ERROR) {
            int err = WSAGetLastError();
            if (err == WSAETIMEDOUT) continue;           // timeout – check m_running
            if (!m_running.load())   break;              // socket closed during Stop()
            Log("[UDP] recvfrom error: " + std::to_string(err));
            continue;
        }

        if (n == 0) continue;

        // Build a readable sender address
        char senderIp[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &senderAddr.sin_addr, senderIp, sizeof(senderIp));

        {
            std::ostringstream oss;
            oss << "[UDP] Received " << n << " bytes from "
                << senderIp << ":" << ntohs(senderAddr.sin_port);
            Log(oss.str());
        }

        // -- Forward via TCP ------------------------------------------------
        // Try to connect if not already connected
        if (!ConnectTcp()) {
            Log("[TCP] Skipping packet (not connected).");
            continue;
        }

        {
            std::lock_guard<std::mutex> lock(m_tcpMutex);
            int sent = send(m_tcpSocket, buf.data(), n, 0);
            if (sent == SOCKET_ERROR) {
                Log("[TCP] send error: " + std::to_string(WSAGetLastError()) + " – reconnecting...");
                closesocket(m_tcpSocket);
                m_tcpSocket = INVALID_SOCKET;
            } else {
                std::ostringstream oss;
                oss << "[TCP] Forwarded " << sent << " bytes to "
                    << m_tcpIp << ":" << m_tcpPort;
                Log(oss.str());
            }
        }
    }
}
