#!/bin/bash

# Scribble Game - Voice Chat Testing Script
# This script helps test Phase 6 WebRTC voice chat functionality

set -e

RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

print_header() {
    echo ""
    echo -e "${BLUE}========================================${NC}"
    echo -e "${BLUE}$1${NC}"
    echo -e "${BLUE}========================================${NC}"
    echo ""
}

print_success() {
    echo -e "${GREEN}✓${NC} $1"
}

print_error() {
    echo -e "${RED}✗${NC} $1"
}

print_info() {
    echo -e "${YELLOW}→${NC} $1"
}

print_header "Scribble Game - Voice Chat Testing"

# Check if server is built
if [ ! -f "build/scribble_server" ]; then
    print_error "Server not built. Building now..."
    ./build.sh
fi

# Function to check if port is available
check_port() {
    local port=$1
    if lsof -Pi :$port -sTCP:LISTEN -t >/dev/null 2>&1 ; then
        return 1
    else
        return 0
    fi
}

# Function to start server
start_server() {
    local port=${1:-8000}
    
    print_info "Starting server on port $port..."
    
    if ! check_port $port; then
        print_error "Port $port is already in use"
        return 1
    fi
    
    # Start server in background
    ./build/scribble_server $port > server.log 2>&1 &
    SERVER_PID=$!
    
    # Wait for server to start
    sleep 2
    
    # Check if server is running
    if ps -p $SERVER_PID > /dev/null; then
        print_success "Server started (PID: $SERVER_PID)"
        echo $SERVER_PID > .server.pid
        return 0
    else
        print_error "Server failed to start. Check server.log"
        return 1
    fi
}

# Function to stop server
stop_server() {
    if [ -f .server.pid ]; then
        local pid=$(cat .server.pid)
        if ps -p $pid > /dev/null; then
            print_info "Stopping server (PID: $pid)..."
            kill $pid
            rm .server.pid
            print_success "Server stopped"
        else
            print_info "Server not running"
            rm .server.pid
        fi
    else
        print_info "Server PID file not found"
    fi
}

# Function to open test client
open_client() {
    local port=${1:-8000}
    
    print_info "Starting HTTP server for test client on port $port..."
    
    if ! check_port $port; then
        print_error "Port $port is already in use"
        return 1
    fi
    
    # Start Python HTTP server in background
    python3 -m http.server $port > /dev/null 2>&1 &
    HTTP_PID=$!
    echo $HTTP_PID > .http.pid
    
    sleep 1
    
    if ps -p $HTTP_PID > /dev/null; then
        print_success "HTTP server started (PID: $HTTP_PID)"
        
        # Open browser
        local url="http://localhost:$port/test_client_voice.html"
        print_info "Opening browser: $url"
        
        if command -v xdg-open > /dev/null; then
            xdg-open "$url"
        elif command -v open > /dev/null; then
            open "$url"
        else
            print_info "Please open manually: $url"
        fi
        
        return 0
    else
        print_error "HTTP server failed to start"
        return 1
    fi
}

# Function to stop HTTP server
stop_http() {
    if [ -f .http.pid ]; then
        local pid=$(cat .http.pid)
        if ps -p $pid > /dev/null; then
            print_info "Stopping HTTP server (PID: $pid)..."
            kill $pid
            rm .http.pid
            print_success "HTTP server stopped"
        else
            rm .http.pid
        fi
    fi
}

# Function to run automated tests
run_tests() {
    print_header "Running Automated Tests"
    
    print_info "Test 1: Checking build files..."
    if [ -f "webrtc_signaling.h" ]; then
        print_success "webrtc_signaling.h found"
    else
        print_error "webrtc_signaling.h not found"
    fi
    
    if [ -f "websocket_server.h" ]; then
        print_success "websocket_server.h found"
    else
        print_error "websocket_server.h not found"
    fi
    
    if [ -f "test_client_voice.html" ]; then
        print_success "test_client_voice.html found"
    else
        print_error "test_client_voice.html not found"
    fi
    
    print_info "Test 2: Checking WebRTC integration..."
    if grep -q "handleWebRTCOffer" websocket_server.h; then
        print_success "WebRTC handlers found in server"
    else
        print_error "WebRTC handlers not found"
    fi
    
    print_info "Test 3: Checking frontend WebRTC..."
    if grep -q "createPeerConnection" test_client_voice.html; then
        print_success "WebRTC functions found in client"
    else
        print_error "WebRTC functions not found"
    fi
    
    echo ""
    print_success "Automated tests complete!"
}

# Function to show logs
show_logs() {
    if [ -f "server.log" ]; then
        print_info "Showing last 20 lines of server log:"
        echo ""
        tail -20 server.log
    else
        print_error "server.log not found. Is server running?"
    fi
}

# Function to show status
show_status() {
    print_header "Server Status"
    
    if [ -f .server.pid ]; then
        local pid=$(cat .server.pid)
        if ps -p $pid > /dev/null; then
            print_success "Server running (PID: $pid)"
        else
            print_error "Server not running (stale PID file)"
            rm .server.pid
        fi
    else
        print_info "Server not running"
    fi
    
    if [ -f .http.pid ]; then
        local pid=$(cat .http.pid)
        if ps -p $pid > /dev/null; then
            print_success "HTTP server running (PID: $pid)"
        else
            print_error "HTTP server not running (stale PID file)"
            rm .http.pid
        fi
    else
        print_info "HTTP server not running"
    fi
}

# Cleanup on exit
cleanup() {
    echo ""
    print_info "Cleaning up..."
    stop_server
    stop_http
    print_success "Cleanup complete"
}

trap cleanup EXIT

# Main script
case "${1:-help}" in
    start)
        start_server
        open_client
        print_header "Ready for Testing!"
        print_info "Server: ws://localhost:8000/ws"
        print_info "Client: http://localhost:8000/test_client_voice.html"
        echo ""
        print_info "Testing Instructions:"
        echo "  1. Open test client in 2+ browser windows"
        echo "  2. Create room in first window"
        echo "  3. Join room in other windows"
        echo "  4. Allow microphone access"
        echo "  5. Click 'Unmute' button"
        echo "  6. Talk and verify audio works"
        echo ""
        print_info "Press Ctrl+C to stop"
        wait
        ;;
    stop)
        stop_server
        stop_http
        ;;
    restart)
        stop_server
        stop_http
        sleep 1
        start_server
        open_client
        ;;
    test)
        run_tests
        ;;
    logs)
        show_logs
        ;;
    status)
        show_status
        ;;
    client)
        open_client
        print_info "Press Ctrl+C to stop HTTP server"
        wait
        ;;
    help|*)
        echo "Scribble Game - Voice Chat Testing Script"
        echo ""
        echo "Usage: $0 [command]"
        echo ""
        echo "Commands:"
        echo "  start    - Start server and open test client (default)"
        echo "  stop     - Stop server and HTTP server"
        echo "  restart  - Restart everything"
        echo "  test     - Run automated tests"
        echo "  logs     - Show server logs"
        echo "  status   - Show server status"
        echo "  client   - Open test client only"
        echo "  help     - Show this help"
        echo ""
        echo "Examples:"
        echo "  $0 start         # Start everything"
        echo "  $0 test          # Run tests"
        echo "  $0 logs          # View logs"
        echo "  $0 stop          # Stop all"
        ;;
esac