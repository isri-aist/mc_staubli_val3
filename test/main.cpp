#include <socket/tcp_socket.h>

int main(int argc, char ** argv)
{

  TcpClient client("172.16.0.8", 11002);
  client.connect();

  TcpClient client_motion("172.16.0.8", 11000);
  client_motion.connect();

  float coords[6] = {40.782799860451727, 11.82398038260367, 19.069215389042355,
                     12.698848214333202, 17.4620155282777,  14.292031673147342};
  client_motion.setBuffer(coords);

  while(true)
  {
  }

  return 0;
}
