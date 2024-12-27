#include "multicast.h"
#include "log.h"

MulticastReceiver::MulticastReceiver() : socket_fd_(-1), initialized_(false) {}

MulticastReceiver::~MulticastReceiver() {
  if (initialized_) {
    close_receiver();
  }
}

void MulticastReceiver::initialize(uint16_t port,
                                   const std::string& multicast_address,
                                   const std::string& interface_address) {
  socket_fd_ = socket(AF_INET, SOCK_DGRAM, 0);
  if (socket_fd_ < 0) {
    Logger::Error("Error creating socket!");
    return;
  }

  int reuse = 1;
  if (setsockopt(socket_fd_, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0) {
    Logger::Error("Error setting SO_REUSEADDR!");
    return;
  }

  addr_.sin_family = AF_INET;
  addr_.sin_port = htons(port);
  addr_.sin_addr.s_addr = INADDR_ANY;

  if (bind(socket_fd_, (struct sockaddr*)&addr_, sizeof(addr_)) < 0) {
    Logger::Error("Error binding socket!");
    return;
  }

  mreq_.imr_multiaddr.s_addr = inet_addr(multicast_address.c_str());
  mreq_.imr_interface.s_addr = inet_addr(interface_address.c_str());

  if (setsockopt(socket_fd_, IPPROTO_IP, IP_ADD_MEMBERSHIP, &mreq_, sizeof(mreq_)) < 0) {
    Logger::Error("Error joining multicast group!");
    return;
  }

  Logger::Info("Multicast receiver initialized: port = {}, multicast address = {}, interface address = {}",
               port, multicast_address, interface_address);

  initialized_ = true;
}

ssize_t MulticastReceiver::receive(char* buffer, size_t buffer_size) {
  if (!initialized_) {
    Logger::Error("Receiver not initialized!");
    return -1;
  }

  ssize_t bytes_received = recvfrom(socket_fd_, buffer, buffer_size, 0, nullptr, nullptr);
  if (bytes_received < 0) {
    Logger::Error("Error receiving data!");
  } else {
    Logger::Info("Received {} bytes of multicast data.", bytes_received);
  }

  return bytes_received;
}

void MulticastReceiver::close_receiver() {
  if (initialized_) {
    if (setsockopt(socket_fd_, IPPROTO_IP, IP_DROP_MEMBERSHIP, &mreq_, sizeof(mreq_)) < 0) {
      Logger::Error("Error leaving multicast group!");
    }

    if (close(socket_fd_) < 0) {
      Logger::Error("Error closing socket!");
    }

    Logger::Info("Multicast receiver closed.");
    initialized_ = false;
  }
}
