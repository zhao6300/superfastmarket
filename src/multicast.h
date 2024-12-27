#ifndef MULTICAST_RECEIVER_H
#define MULTICAST_RECEIVER_H

#include <cstdint>
#include <string>
#include <iostream>

#ifdef __cplusplus
extern "C" {
#endif
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include <netinet/ip.h>
#ifdef __cplusplus
}
#endif

class MulticastReceiver {
 private:
  int socket_fd_;
  struct sockaddr_in addr_;
  bool initialized_;
  struct ip_mreq mreq_;  // Multicast group membership

 public:
  MulticastReceiver();
  ~MulticastReceiver();

  /**
   * @brief Initialize the multicast receiver.
   * @param port The port number to bind the receiver.
   * @param multicast_address The multicast address to listen on.
   * @param interface_address Optional interface address to bind to. Default is "0.0.0.0".
   */
  void initialize(uint16_t port,
                  const std::string& multicast_address,
                  const std::string& interface_address = "0.0.0.0");

  /**
   * @brief Receive data from the multicast group.
   * @param buffer The buffer to store received data.
   * @param buffer_size The size of the buffer.
   * @return The number of bytes received.
   */
  ssize_t receive(char* buffer, size_t buffer_size);

  /**
   * @brief Close the multicast receiver.
   */
  void close_receiver();
};

#endif  // MULTICAST_RECEIVER_H
