# Chat Server

## Project Overview

This project is a multi-room chat application with a concurrent C++ server and a web-based client. Clients communicate with the server through WebSockets using a custom binary protocol. Users can select a username, create and join rooms, send text and images, view online users, and access previous messages in each room.

## Requirements

- 64-bit Windows 10 or 11
- MSYS2 (UCRT64 environment)
- GCC/G++ with C++17 support
- CMake and Ninja
- zlib
- A modern web browser (such as Chrome, Edge, or Firefox)

IXWebSocket is included in the `IXWebSocket/` directory and is built along with the server. No separate IXWebSocket installation, database, Node.js, or frontend framework is required.

## Installation

### 1. Install MSYS2

Download and install MSYS2 from [https://www.msys2.org/](https://www.msys2.org/).

Use the default installation directory, `C:\msys64`, because the provided batch files use this location. If a different installation directory is used, update the MSYS2 paths in `build.bat` and `start.bat` accordingly.

Open the **MSYS2 UCRT64** terminal from the Windows Start menu and run:

```bash
pacman -Syu
```

Accept the update prompts. If prompted to close the terminal during the update, allow it to close, reopen the UCRT64 terminal, and run the command again.

Repeat `pacman -Syu` until the terminal reports:

```text
there is nothing to do
```

**Do not proceed to Step 2 until all updates have been completed.** MSYS2 requires full system upgrades, and installing packages on a partially updated system may cause dependency conflicts.

### 2. Install the required packages

In the MSYS2 UCRT64 terminal, run the following command:

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-zlib
```

Accept the installation prompts. This installs the C/C++ compiler, CMake, Ninja, zlib, and their dependencies.

If the installation fails due to conflicting GCC libraries or unsatisfied dependencies, return to Step 1 and ensure that MSYS2 is fully updated. Do not force-remove packages or bypass dependency checks.

After installation, verify that the development tools are installed correctly by running:

```bash
g++ --version
cmake --version
ninja --version
```

Each command should display its corresponding software version.

### 3. Build the application

Extract the ZIP. Ensure the `IXWebSocket/` and `frontend/` directories are present alongside `CMakeLists.txt`.

Open PowerShell in the extracted project directory and run:

```powershell
.\build.bat
```

The script configures the project using CMake and Ninja, compiles IXWebSocket and the chat server, and generates `bin\chat_server.exe`. The `build/` and `bin/` directories are generated during compilation and do not need to be included in the source submission.

## Running the Application

After building, run the following command from the project directory (or double-click `start.bat`):

```powershell
.\start.bat
```

This starts the server in a separate terminal and opens `frontend/index.html` in the default browser. The application connects to the local WebSocket server at `ws://127.0.0.1:8080/`.

Keep the server terminal open while using the application. To stop the server, press Enter in the server terminal.

## Using the Application

1. Enter a unique username consisting of 1–24 letters.
2. Create a room using a name consisting of 1–24 letters.
3. Click a room in the room list to join it.
4. Enter a text message and send it, or use the image upload control to send a PNG or JPEG image.
5. To simulate multiple clients, open `frontend/index.html` in another browser tab and enter a different username. Join the same room to exchange messages.
6. Switch between rooms to view their separate message histories. Newly connected users can also see stored history when joining a room.

Text messages are limited to 4096 bytes and image uploads are limited to 5 MiB. Each room retains up to 100 messages or 20 MiB of encoded message data, whichever limit is reached first. The oldest messages are removed when necessary.

## Implementation

### Server

The server uses C++17 and IXWebSocket to handle concurrent WebSocket connections. User and room data are stored in hash maps, room membership is tracked using unordered sets, and room history is stored in a deque. Mutexes protect shared data and coordinate broadcasts with room history delivery. Weak and shared pointers are used to manage access to WebSocket connections. A custom thread pool was initially considered but was not needed because IXWebSocket already provides concurrent connection handling.

### Client

The client uses HTML for structure, CSS for styling, and JavaScript for handling user interactions and WebSocket communication. Each binary packet begins with a one-byte opcode identifying its request or response type, followed by the payload. The client encodes requests and decodes server responses to update the interface.

## Project Files

| **File or directory** | **Purpose** |
| --- | --- |
| `main.cpp` | Server initialization and shutdown |
| `server.cpp`, `server.h` | Connection events, request handlers, validation, and broadcasting |
| `User.h` | User session data and connection reference |
| `Room.h` | Room membership and message history |
| `Protocol.h` | Binary request and response opcodes |
| `frontend/` | HTML, CSS, and JavaScript client |
| `IXWebSocket/` | Third-party WebSocket library source and license |
| `CMakeLists.txt` | Build configuration |
| `build.bat` | Build script |
| `start.bat` | Application startup script |

## Limitations and Troubleshooting

- The supplied configuration is intended for local use on one Windows computer. Multiple browser tabs can act as separate clients.
- User sessions, rooms, and message history are stored in memory and are lost when the server stops. There are no required data files.
- Usernames are session-based and do not require authentication. TLS encryption is disabled as the application is intended for local use.
- If MSYS2 reports conflicting packages or unsatisfied dependencies during installation, run `pacman -Syu` in the UCRT64 terminal until all updates have been completed. Then retry the package installation command. If the system update itself fails, refer to the official MSYS2 update documentation linked below.
- If the compiler is not found, verify that MSYS2 was installed at `C:\msys64` and that the UCRT64 packages were installed.
- If a build fails after moving the project, delete its generated `build/` directory and run `build.bat` again.
- If the server cannot start, ensure another process is not already using port 8080.
- If the frontend reports a connection error, confirm the server is running and refresh the page. If necessary, open the HTML file in another modern browser.

## References

- IXWebSocket: [https://github.com/machinezone/IXWebSocket](https://github.com/machinezone/IXWebSocket)
- IXWebSocket documentation: [https://machinezone.github.io/IXWebSocket/usage/](https://machinezone.github.io/IXWebSocket/usage/)
- MSYS2 installation and updates: [https://www.msys2.org/](https://www.msys2.org/) and [https://www.msys2.org/docs/updating/](https://www.msys2.org/docs/updating/)
- CMake: [https://cmake.org/](https://cmake.org/)
