# Requirements
+ Windows OS
+ Visual Studio, MSVC v143
+ Qt 6.11.2, MSVC 2022 64-bit
+ Qt Visual Studio Tools
+ CMAKE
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
2. Open ABC3D.sln in Visual Studio
3. Download the Qt installer: https://www.qt.io/development/download-qt-installer-oss
4. Install Qt for development, Qt 6.11.2 MSVC 2022 64-bit to C:\Qt
5. Install Qt Visual Studio tools: https://doc.qt.io/qtvstools/qtvstools-how-to-install.html
6. In Visual Studio go to Extensions -> Qt VS Tools -> Qt Versions and import a Qt version.
7. Ensure cmake --version works in the terminal and CMAKE is on PATH.
8. Run in Debug or Release x64