set(PROGRAM_NAME MCControlStaubli)
set(CMAKE_INSTALL_RPATH "$ENV{LD_LIBRARY_PATH}")

include_directories(include)

add_subdirectory(socket)

set(HEADERS STAUBLIControlType.h STAUBLIControl.h ControlMode.h thread.h)
set(SOURCES main.cpp STAUBLIControl.cpp)

add_executable(${PROGRAM_NAME} ${SOURCES} ${HEADERS})
target_include_directories(
  ${PROGRAM_NAME} PUBLIC $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
                         $<INSTALL_INTERFACE:include>)
target_link_libraries(${PROGRAM_NAME} PUBLIC mc_rtc::mc_control
                                             Boost::program_options tcp_client)

# CAP_SYS_NICE is required to set the SCHED_DEADLINE policy, we set it on the
# generated executable and the installed one
set(JOB_POOL_OPTION)
if(${CMAKE_VERSION} VERSION_GREATER "3.14")
  set(JOB_POOL_OPTION JOB_POOL console)
endif()
add_custom_target(
  setcap_MCControlVal3 ALL
  COMMAND ${SUDO} -S ${SETCAP} cap_sys_nice+eip $<TARGET_FILE:${PROGRAM_NAME}>
  DEPENDS ${PROGRAM_NAME} ${JOB_POOL_OPTION})

install(TARGETS ${PROGRAM_NAME} DESTINATION bin)
install(
  CODE "execute_process(COMMAND ${SUDO} -S ${SETCAP} cap_sys_nice+eip ${CMAKE_INSTALL_PREFIX}/bin/${PROGRAM_NAME})"
)
