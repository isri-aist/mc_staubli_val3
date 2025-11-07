#include <arpa/inet.h>
#include <iostream>

// TODO remove
#include <cmath>

#include <socket/tcp_socket.h>

TcpClient::TcpClient(const std::string & ip, int port)
: ip_(ip), port_(port), is_connected(false), is_running(true), tx_buffer({})
{
}

TcpClient::~TcpClient()
{
  is_running = false;
  if(rx_thread.joinable())
  {
    rx_thread.join();
  }

  if(tx_thread.joinable())
  {
    tx_thread.join();
  }

  close(socket_fd);
}

void TcpClient::setAddress(const std::string & ip, int port)
{
  ip_ = ip;
  port_ = port;
}

void TcpClient::connect()
{
  while(!is_connected)
  {
    socket_fd = socket(AF_INET, SOCK_STREAM, 0);
    if(socket_fd < 0)
    {
      std::cout << "[TcpClient] Socket creation failed on :" << ip_ << std::endl;
      std::this_thread::sleep_for(std::chrono::seconds(2));
      continue;
    }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port_);
    inet_pton(AF_INET, ip_.c_str(), &addr.sin_addr);

    std::cout << "[TcpClient] Connecting to " + ip_ + ":" + std::to_string(port_) + "..." << std::endl;
    if(::connect(socket_fd, (sockaddr *)&addr, sizeof(addr)) < 0)
    {
      std::cout << "[TcpClient] Connection failed. Retrying..." << std::endl;
      close(socket_fd);
      std::this_thread::sleep_for(std::chrono::seconds(2));
      continue;
    }

    // Need to send an empty buffer to initialize the communication
    setBuffer(tx_buffer);
    sendBuffer();

    is_connected = true;
    std::cout << "[TcpClient] Connected successfully. (" << ip_ << ":" << port_ << ")" << std::endl;
  }

  rx_thread = std::thread(&TcpClient::recv_thread, this);
  tx_thread = std::thread(&TcpClient::trx_thread, this);
}

void TcpClient::recv_thread()
{
  while(is_running)
  {
    while(is_connected)
    {
      ssize_t bytes = 0;
      {
        const std::lock_guard<std::mutex> lock(rx_buffer_mtx);
        bytes = recv(socket_fd, rx_buffer, sizeof(rx_buffer), 0);
      }

      if(bytes <= 0)
      {
        std::cout << "[TcpClient][Receiver] Connection closed by server." << std::endl;
        is_connected = false;
      }

      std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    connect();
  }
}

void TcpClient::trx_thread()
{
  while(is_running)
  {
    while(is_connected)
    {
      if(sendBuffer() <= 0)
      {
        std::cout << "[TcpClient][TRANSMITTER] Send failed. Retrying to connect" << std::endl;
        is_connected = false;
        break;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    connect();
  }
}

void TcpClient::setBuffer(const float * buffer)
{
  std::lock_guard<std::mutex> lock(tx_buffer_mtx);
  std::memcpy(tx_buffer, buffer, sizeof(tx_buffer));
}

float * TcpClient::getBuffer()
{
  std::lock_guard<std::mutex> lock(rx_buffer_mtx);
  return rx_buffer;
}

int TcpClient::sendBuffer()
{
  const std::lock_guard<std::mutex> lock(tx_buffer_mtx);
  return send(socket_fd, tx_buffer, sizeof(tx_buffer), 0);
}
