cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    add_compile_options("$<$<AND:$<C_COMPILER_ID:MSVC>,$<COMPILE_LANGUAGE:C>>:/utf-8>")
    add_compile_options("$<$<AND:$<CXX_COMPILER_ID:MSVC>,$<COMPILE_LANGUAGE:CXX>>:/utf-8>")
    add_compile_options("$<$<AND:$<CXX_COMPILER_ID:MSVC>,$<COMPILE_LANGUAGE:CXX>>:/Zc:__cplusplus>")
    project(dummy)
endif()

set(TPSTUB_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../tp_stub CACHE PATH "Path to tp_stub directory")
include(${TPSTUB_DIR}/krkrz.cmake)

# live2d ドライバライブラリ
#   Live2D Cubism Core は環境変数 CUBISM_SDK_CORE (Cubism SDK の Core フォルダ) を
#   ドライバ側 CMake が参照する (動作確認済みより古い Core はエラー)。README.md 参照。
# GPU 版 (本体の GPU モード = SDL_GPU 向け): ドライバのメッシュ出力版 (USE_MESH) を使い、
# 描画列を本体の 2D メッシュ描画口 (tp_stub の TVPGpuDrawMesh2D) へ渡して描く。
# 本体の構成から組み込むとき (KRKRZ_CANVAS_GPU が ON) は既定で GPU 版になる
if(DEFINED KRKRZ_CANVAS_GPU AND KRKRZ_CANVAS_GPU)
    set(_krkrlive2d_gpu_default ON)
else()
    set(_krkrlive2d_gpu_default OFF)
endif()
option(KRKRLIVE2D_GPU "Build the GPU (SDL_GPU) version that draws through TVPGpuDrawMesh2D" ${_krkrlive2d_gpu_default})

option(USE_D3D9 "" OFF)
option(USE_SHARED "" OFF)
if(KRKRLIVE2D_GPU)
    set(USE_GLES2 OFF CACHE BOOL "" FORCE)
    set(USE_MESH ON CACHE BOOL "" FORCE)
else()
    set(USE_GLES2 ON CACHE BOOL "" FORCE)
    set(USE_MESH OFF CACHE BOOL "" FORCE)
endif()
# live2d ドライバ側は SDK 配布用の install() 一式 (gles2glad/<arch>/lib/*.lib,
# .../include/*.h) を持つが、krkrz プラグインとして組み込むときの配布物は
# プラグイン DLL だけ。そのまま install すると bin/ に SDK 一式が混ざるので抑止する。
set(LIVE2DDRIVER_INSTALL OFF CACHE BOOL "Generate install rules for live2d driver SDK" FORCE)
# 同様に KTX-Software (wtnbgo fork custom ブランチ) の install も抑止する
set(KTX_INSTALL OFF CACHE BOOL "Generate libktx install rules" FORCE)

# ドライバソースの取得方針:
#   1. 環境変数 LIVE2DLIB_FOLDER が指すパスにソースがあればそれを使う (ローカル開発用)
#   2. 無ければ GitHub (wtnbgo/live2d) から取得してビルドする
set(LIVE2DLIB_FOLDER "$ENV{LIVE2DLIB_FOLDER}" CACHE PATH "Path to local live2d driver library source")
if(LIVE2DLIB_FOLDER AND EXISTS "${LIVE2DLIB_FOLDER}/CMakeLists.txt")
    message(STATUS "live2d driver: using local source at ${LIVE2DLIB_FOLDER}")
    add_subdirectory(${LIVE2DLIB_FOLDER} ${CMAKE_CURRENT_BINARY_DIR}/live2ddriver)
else()
    message(STATUS "live2d driver: fetching from https://github.com/wtnbgo/live2d.git")
    include(FetchContent)
    FetchContent_Declare(live2ddriver
        GIT_REPOSITORY https://github.com/wtnbgo/live2d.git
        GIT_TAG main
        GIT_SUBMODULES_RECURSE ON
    )
    FetchContent_MakeAvailable(live2ddriver)
endif()

krkrz_plugin(krkrlive2d
    NCBIND
    SOURCES
        src/Live2D.h
        src/Live2D.cpp
        src/Live2DGpuSink.h
        src/Live2DGpuSink.cpp
        src/LicensesGen.cpp
        src/utils.cpp
        src/MemoryAllocator.cpp
    LIBRARIES
        live2ddriver
)
