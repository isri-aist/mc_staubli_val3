#pragma once

#include <atomic>
#include <chrono>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <unistd.h>
#include <vector>

#include <netinet/in.h>
#include <sys/socket.h>

class TcpClient
{
public:
  TcpClient(const std::string & ip, int port);
  ~TcpClient();

  void setAddress(const std::string & ip, int port);

  void setInitBuffer(const float * buffer = {});

  inline void start()
  {
    is_running = true;
  }
  inline void stop()
  {
    is_running = false;
    is_connected = false;
  }

  void connect();

  inline bool isConnected()
  {
    return is_connected;
  }

  void setBuffer(const float * buffer);
  float * getBuffer();

private:
  std::string ip_;
  int port_;
  int socket_fd;

  std::mutex rx_buffer_mtx;
  std::mutex tx_buffer_mtx;
  std::mutex io_sync_mtx;

  std::atomic<bool> is_running;
  std::atomic<bool> is_connected;

  std::thread rx_thread;
  std::thread tx_thread;

  float rx_buffer[6];
  float tx_buffer[6];

  int sendBuffer();

  void recv_thread();
  void trx_thread();
};
