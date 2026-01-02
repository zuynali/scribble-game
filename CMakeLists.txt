cmake_minimum_required(VERSION 3.10)
project(ScribbleGameServer VERSION 1.0.0 LANGUAGES CXX)

# Set C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Compiler flags
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -O2")
set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -g -O0")
set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} -O3")

# Find required packages
find_package(Threads REQUIRED)

# Option to use system-installed Crow or download it
option(USE_SYSTEM_CROW "Use system-installed Crow library" OFF)

# Include directories
include_directories(${CMAKE_SOURCE_DIR})

# Source files
set(SOURCES
    server_main.cpp
)

# Header files (for IDE support)
set(HEADERS
    btree.h
    hashtable.h
    models.h
    database_manager.h
    game_logic.h
    score_manager.h
    message_types.h
    client_connection.h
    websocket_server.h
)

# Create executable
add_executable(scribble_server ${SOURCES} ${HEADERS})

# Link libraries
target_link_libraries(scribble_server 
    PRIVATE 
    Threads::Threads
    ${CMAKE_DL_LIBS}
)

# Installation rules
install(TARGETS scribble_server
    RUNTIME DESTINATION bin
)

# Install data files
install(FILES words.txt
    DESTINATION share/scribble_game
    OPTIONAL
)

# Create words.txt if it doesn't exist
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/words.txt")
    message(STATUS "Creating default words.txt file")
    file(WRITE "${CMAKE_CURRENT_SOURCE_DIR}/words.txt" 
        "cat\ndog\nhouse\ntree\ncar\nphone\ncomputer\nbook\npencil\nchair\n")
endif()

# Print build information
message(STATUS "")
message(STATUS "=== Scribble Game Server Build Configuration ===")
message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "C++ compiler: ${CMAKE_CXX_COMPILER}")
message(STATUS "C++ flags: ${CMAKE_CXX_FLAGS}")
message(STATUS "Install prefix: ${CMAKE_INSTALL_PREFIX}")
message(STATUS "===============================================")
message(STATUS "")
