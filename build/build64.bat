@echo off
setlocal
rem Requires Visual Studio 2022 with C++ tools, CMake and Conan 2.
set "source=%~dp0.."
set "out=%~dp0x64"

conan profile detect --exist-ok || exit /b 1
rem Expat's UTF-8 sources must also build on non-UTF-8 Windows code pages.
conan install "%source%" --output-folder="%out%" --build=missing ^
  -s arch=x86_64 -s build_type=Release -s compiler.cppstd=20 -s compiler.runtime=static ^
  -c "expat/*:tools.build:cflags=['/utf-8']" -o "&:unitTests=False" || exit /b 1

cmake -S "%source%" -B "%out%" -G "Visual Studio 17 2022" -A x64 ^
  -DBUILD_SHARED_LIBS=ON -DEXIV2_ENABLE_DYNAMIC_RUNTIME=OFF -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded ^
  -DEXIV2_BUILD_EXIV2_COMMAND=OFF -DBUILD_TESTING=OFF || exit /b 1
cmake --build "%out%" --config Release --target exiv2lib --parallel || exit /b 1
