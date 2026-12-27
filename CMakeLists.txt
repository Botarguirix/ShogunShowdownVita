cmake_minimum_required(VERSION 3.16)
if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
  set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake")
endif()
project(ShogunVita C CXX)
include("${VITASDK}/share/vita.cmake" REQUIRED)
set(CMAKE_CXX_STANDARD 17)
set(VITA_APP_NAME "Shogun Showdown")
set(VITA_TITLEID "SHGN00001")
set(VITA_VERSION "00.11")
set(VITA_MKSFOEX_FLAGS "${VITA_MKSFOEX_FLAGS} -d ATTRIBUTE2=12")
# Logica del juego traducida (tools/compila.sh la genera); es privada y nunca se publica.
file(GLOB GEN CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/build/gen/*.cpp)
if(NOT GEN)
  message(FATAL_ERROR "Falta build/gen: usar tools/compila.sh vita")
endif()
file(GLOB SRC CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/unity/*.cpp ${CMAKE_SOURCE_DIR}/src/rt/*.cpp ${CMAKE_SOURCE_DIR}/src/audio/*.cpp ${CMAKE_SOURCE_DIR}/src/dibujo/*.cpp ${CMAKE_SOURCE_DIR}/src/mods/*.cpp ${CMAKE_SOURCE_DIR}/src/vita/*.cpp)
add_executable(shogun ${SRC} ${GEN})
set_source_files_properties(${GEN} PROPERTIES COMPILE_OPTIONS "-w")
set_source_files_properties(${CMAKE_SOURCE_DIR}/src/audio/cuentas.cpp PROPERTIES COMPILE_OPTIONS "-O3;-funsafe-math-optimizations")
target_include_directories(shogun PRIVATE src build/gen)
target_compile_options(shogun PRIVATE -O2 -Wall -Wextra -Wno-psabi -Wno-invalid-offsetof -fwrapv -fno-strict-aliasing -ffp-contract=off
  -fno-exceptions -fno-unwind-tables -fno-asynchronous-unwind-tables -ffunction-sections -fdata-sections)
target_link_options(shogun PRIVATE -Wl,--gc-sections)
target_link_libraries(shogun vitaGL vitashark SceShaccCgExt mathneon taihen_stub SceShaccCg_stub SceKernelDmacMgr_stub
  SceCommonDialog_stub SceGxm_stub SceDisplay_stub SceSysmodule_stub SceAppMgr_stub SceAppUtil_stub SceCtrl_stub SceTouch_stub ScePvf_stub ScePower_stub SceAudio_stub vorbis ogg z SceLibKernel_stub pthread m c)
vita_create_self(eboot.bin shogun UNSAFE)
# Fuentes del menu MODS, con sus licencias (SIL OFL 1.1).
file(GLOB LETRAS CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/recursos/fuentes/*.ttf ${CMAKE_SOURCE_DIR}/recursos/fuentes/licencias/*.txt)
set(PON "")
foreach(f ${LETRAS})
  file(RELATIVE_PATH r ${CMAKE_SOURCE_DIR}/recursos ${f})
  list(APPEND PON FILE ${f} ${r})
endforeach()
vita_create_vpk(shogun.vpk ${VITA_TITLEID} eboot.bin VERSION ${VITA_VERSION} NAME ${VITA_APP_NAME}
  ${PON}
  FILE ${CMAKE_SOURCE_DIR}/sce_sys/icon0.png sce_sys/icon0.png
  FILE ${CMAKE_SOURCE_DIR}/sce_sys/pic0.png sce_sys/pic0.png
  FILE ${CMAKE_SOURCE_DIR}/sce_sys/livearea/contents/bg.png sce_sys/livearea/contents/bg.png
  FILE ${CMAKE_SOURCE_DIR}/sce_sys/livearea/contents/startup.png sce_sys/livearea/contents/startup.png
  FILE ${CMAKE_SOURCE_DIR}/sce_sys/livearea/contents/template.xml sce_sys/livearea/contents/template.xml)
