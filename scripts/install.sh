#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="$ROOT_DIR/build"

echo "==> Building Unikey Ubuntu..."
cmake -S "$ROOT_DIR" -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD_DIR" -j"$(nproc)"

echo "==> Running unit tests..."
ctest --test-dir "$BUILD_DIR" --output-on-failure

echo "==> Installing binaries and IBus component (requires sudo)..."
sudo cmake --install "$BUILD_DIR"

echo "==> Setting up /dev/uinput udev rule for Wayland/X11 Direct Mode..."
sudo cp "$ROOT_DIR/data/99-unikey-ubuntu-uinput.rules" /etc/udev/rules.d/
sudo udevadm control --reload-rules
sudo udevadm trigger /dev/uinput || true
sudo usermod -aG input "$USER"

echo "==> Updating IBus cache and restarting IBus..."
sudo ibus write-cache --system || true
ibus write-cache || true
ibus restart || true

echo ""
echo "Cài đặt hoàn tất!"
echo "Lưu ý:"
echo "1. Nếu bạn vừa được thêm vào nhóm 'input', hãy Đăng xuất (Log out) và Đăng nhập lại để uinput có hiệu lực trên Wayland."
echo "2. Vào Settings -> Keyboard -> Input Sources -> Add '+' -> Vietnamese -> chọn 'Unikey Ubuntu (Không gạch chân)'."
