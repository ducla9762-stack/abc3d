# Requirements
+ Windows OS
+ Visual Studio, MSVC v143
+ Qt 6.11.2, MSVC 2022 64-bit
+ Qt Visual Studio Tools
+ CMAKE
+ Git
+ OpenGL

# Building and Running
There are two ways to run ABC3D. The first is to download and run the installer executable and installing the built program. The second is running the code from the Visual Studio solution.

## Running the Built Program Installer
1. Download the release installer executable at https://abc3d.me
2. Run the installer executable
3. ABC3D is unsigned software so you will have to proceed through a Windows SmartScreen warning.
4. After installing, simply run the installed ABC3D executable.

## Running the Code
1. Pull the repository
2. Ensure Visual Studio Desktop development with C++, MSVC v143, and a Windows SDK is installed.
3. Open ABC3D.sln in Visual Studio
4. Download the Qt installer: https://www.qt.io/development/download-qt-installer-oss
5. Install Qt for development, Qt 6.11.2 MSVC 2022 64-bit to C:\Qt
6. Install Qt Visual Studio tools: https://doc.qt.io/qtvstools/qtvstools-how-to-install.html
7. In Visual Studio go to Extensions -> Qt VS Tools -> Qt Versions and import 6.11.2_msvc2022_64.
8. Ensure cmake --version works in the terminal, and that it is 3.27 or newer, and CMAKE is on PATH.
9. Ensure Git --version works in the terminal and Git is on PATH.
10. Restart Visual Studio after installing Qt Visual Studio Tools or changing PATH.
11. Run in Debug or Release x64

Note that the first build requires an internet connection and may take a while as ABC3D needs to acquire and build dependencies. Subsequent builds will not take this long as ABC3D will reuse those dependencies.