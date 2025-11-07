add_library(tcp_client SHARED tcp_socket.cpp)

target_include_directories(
  tcp_client PUBLIC $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
                    $<INSTALL_INTERFACE:include>)

install(TARGETS tcp_client LIBRARY DESTINATION lib)
