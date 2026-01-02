#!/bin/bash

# Scribble Game Server - Quick Build Script
# Usage: ./build.sh [clean|run|install]

set -e  # Exit on error

PROJECT_NAME="Scribble Game Server"
BUILD_DIR="build"
INSTALL_PREFIX="/usr/local"

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

# Print colored message
print_msg() {
    echo -e "${GREEN}[BUILD]${NC} $1"
}

print_error() {
    echo -e "${RED}[ERROR]${NC} $1"
}

print_warning() {
    echo -e "${YELLOW}[WARNING]${NC} $1"
}

# Check if required files exist
check_requirements() {
    print_msg "Checking requirements..."
    
    # Check for crow_all.h
    if [ ! -f "crow_all.h" ]; then
        print_warning "crow_all.h not found. Downloading..."
        wget -q https://raw.githubusercontent.com/CrowCpp/Crow/master/include/crow_all.h || {
            print_error "Failed to download crow_all.h"
            exit 1
        }
        print_msg "Downloaded crow_all.h"
    fi
    
    # Check for json.hpp
    if [ ! -f "json.hpp" ]; then
        print_warning "json.hpp not found. Downloading..."
        wget -q https://raw.githubusercontent.com/nlohmann/json/develop/single_include/nlohmann/json.hpp || {
            print_error "Failed to download json.hpp"
            exit 1
        }
        print_msg "Downloaded json.hpp"
    fi
    
    # Check for words.txt
    if [ ! -f "words.txt" ]; then
        print_warning "words.txt not found. Creating default..."
        cat > words.txt << 'EOF'
cat
dog
house
tree
car
phone
computer
book
pencil
chair
table
mountain
ocean
sun
moon
star
flower
bird
fish
apple
banana
elephant
guitar
pizza
camera
balloon
rainbow
butterfly
castle
dragon
rocket
airplane
bicycle
coffee
umbrella
glasses
EOF
        print_msg "Created default words.txt"
    fi
    
    # Check for CMake
    if ! command -v cmake &> /dev/null; then
        print_error "CMake is not installed. Please install it:"
        echo "  Ubuntu/Debian: sudo apt install cmake"
        echo "  Fedora: sudo dnf install cmake"
        exit 1
    fi
    
    # Check for g++
    if ! command -v g++ &> /dev/null; then
        print_error "g++ is not installed. Please install it:"
        echo "  Ubuntu/Debian: sudo apt install build-essential"
        echo "  Fedora: sudo dnf install gcc-c++"
        exit 1
    fi
    
    print_msg "All requirements satisfied ✓"
}

# Clean build directory
clean_build() {
    print_msg "Cleaning build directory..."
    if [ -d "$BUILD_DIR" ]; then
        rm -rf "$BUILD_DIR"
        print_msg "Build directory cleaned"
    else
        print_msg "Build directory doesn't exist, nothing to clean"
    fi
}

# Build project
build_project() {
    print_msg "Starting build for ${PROJECT_NAME}..."
    
    # Create build directory
    if [ ! -d "$BUILD_DIR" ]; then
        mkdir "$BUILD_DIR"
        print_msg "Created build directory"
    fi
    
    # Enter build directory
    cd "$BUILD_DIR"
    
    # Configure with CMake
    print_msg "Configuring with CMake..."
    cmake .. -DCMAKE_BUILD_TYPE=Release || {
        print_error "CMake configuration failed"
        exit 1
    }
    
    # Build
    print_msg "Compiling (this may take a minute)..."
    make -j$(nproc) || {
        print_error "Build failed"
        exit 1
    }
    
    # Go back to project root
    cd ..
    
    print_msg "${GREEN}Build completed successfully! ✓${NC}"
    print_msg "Executable: ${BUILD_DIR}/scribble_server"
}

# Run the server
run_server() {
    if [ ! -f "${BUILD_DIR}/scribble_server" ]; then
        print_error "Server executable not found. Build first."
        exit 1
    fi
    
    PORT=${1:-8080}
    
    print_msg "Starting server on port ${PORT}..."
    print_msg "Press Ctrl+C to stop"
    echo ""
    
    "${BUILD_DIR}/scribble_server" "$PORT"
}

# Install server
install_server() {
    if [ ! -f "${BUILD_DIR}/scribble_server" ]; then
        print_error "Server executable not found. Build first."
        exit 1
    fi
    
    print_msg "Installing to ${INSTALL_PREFIX}..."
    
    cd "$BUILD_DIR"
    sudo make install || {
        print_error "Installation failed"
        exit 1
    }
    cd ..
    
    print_msg "Installation completed ✓"
    print_msg "Run with: scribble_server"
}

# Show usage
show_usage() {
    echo "Usage: $0 [command] [options]"
    echo ""
    echo "Commands:"
    echo "  (none)      - Build the project (default)"
    echo "  clean       - Clean build directory"
    echo "  rebuild     - Clean and build"
    echo "  run [port]  - Build and run server (default port: 8080)"
    echo "  install     - Install to system"
    echo "  help        - Show this help"
    echo ""
    echo "Examples:"
    echo "  $0                  # Build"
    echo "  $0 clean            # Clean build files"
    echo "  $0 rebuild          # Clean and build"
    echo "  $0 run              # Build and run on port 8080"
    echo "  $0 run 3000         # Build and run on port 3000"
    echo "  $0 install          # Install to /usr/local/bin"
}

# Main script
main() {
    echo ""
    echo "╔════════════════════════════════════════╗"
    echo "║   Scribble Game Server Build Script   ║"
    echo "╚════════════════════════════════════════╝"
    echo ""
    
    case "${1:-build}" in
        clean)
            clean_build
            ;;
        build)
            check_requirements
            build_project
            ;;
        rebuild)
            check_requirements
            clean_build
            build_project
            ;;
        run)
            check_requirements
            if [ ! -f "${BUILD_DIR}/scribble_server" ]; then
                build_project
            fi
            run_server "${2:-8080}"
            ;;
        install)
            install_server
            ;;
        help|--help|-h)
            show_usage
            ;;
        *)
            print_error "Unknown command: $1"
            show_usage
            exit 1
            ;;
    esac
}

# Run main
main "$@"
