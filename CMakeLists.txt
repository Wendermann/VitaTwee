cmake_minimum_required(VERSION 3.16)

if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
  if(DEFINED ENV{VITASDK})
    set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "toolchain file")
  else()
    message(FATAL_ERROR "Please define VITASDK to point to your SDK path!")
  endif()
endif()

project(VitaTwee CXX C)
include("${VITASDK}/share/vita.cmake" REQUIRED)

set(VITA_APP_NAME "VitaTwee")
set(VITA_TITLEID "VTW000001")
set(VITA_VERSION "01.00")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -Wno-psabi")

add_executable(${PROJECT_NAME}.elf
  src/main.cpp
  src/app.cpp
  src/account_store.cpp
  src/oauth.cpp
  src/theme.cpp
  src/util.cpp
  src/x_client.cpp
)

target_include_directories(${PROJECT_NAME}.elf PRIVATE
  ${VITASDK}/arm-vita-eabi/include
  ${VITASDK}/arm-vita-eabi/include/jsoncpp
)

target_compile_definitions(${PROJECT_NAME}.elf PRIVATE CURL_STATICLIB)

target_link_libraries(${PROJECT_NAME}.elf
  vita2d
  jsoncpp
  curl
  mbedtls
  mbedx509
  mbedcrypto
  freetype
  png
  jpeg
  bz2
  z
  zstd
  SceGxm_stub
  SceDisplay_stub
  SceCtrl_stub
  SceAppMgr_stub
  SceAppUtil_stub
  SceCommonDialog_stub
  SceSysmodule_stub
  SceNet_stub
  SceNetCtl_stub
  SceRtc_stub
  SceSysmem_stub
  SceKernelThreadMgr_stub
  SceKernelModulemgr_stub
  SceIofilemgr_stub
  SceProcessmgr_stub
  SceLibKernel_stub
  pthread
  c
  m
)

vita_create_self(${PROJECT_NAME}.self ${PROJECT_NAME}.elf)
vita_create_vpk(${PROJECT_NAME}.vpk ${VITA_TITLEID} ${PROJECT_NAME}.self
  VERSION ${VITA_VERSION}
  NAME ${VITA_APP_NAME}
  FILE assets/Roboto-Regular.ttf assets/Roboto-Regular.ttf
  FILE assets/Roboto-Bold.ttf assets/Roboto-Bold.ttf
  FILE assets/cacert.pem assets/cacert.pem
  FILE assets/FONT-LICENSE.txt assets/FONT-LICENSE.txt
  FILE assets/CA-LICENSE.txt assets/CA-LICENSE.txt
  FILE sce_sys/icon0.png sce_sys/icon0.png
  FILE sce_sys/livearea/contents/bg.png sce_sys/livearea/contents/bg.png
  FILE sce_sys/livearea/contents/startup.png sce_sys/livearea/contents/startup.png
  FILE sce_sys/livearea/contents/template.xml sce_sys/livearea/contents/template.xml
)
