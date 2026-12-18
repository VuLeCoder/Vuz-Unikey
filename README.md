# Vuz Unikey

Vuz Unikey là bộ gõ tiếng Việt cho Ubuntu, tích hợp với IBus trên cả X11 và Wayland. Mặc định, bộ gõ dùng **Telex**, bảng mã **Unicode (UTF-8)** và chế độ **Hybrid** để hiển thị chữ trực tiếp, không gạch chân từ đang gõ.

**Phiên bản** 1.0.0 · **Tác giả** VuzLe

## Tính năng

- **Kiểu gõ** gồm Telex, VNI và VIQR.
- **Gõ xen kẽ tiếng Việt và tiếng Anh** trong chế độ Hybrid. Khi bật kiểm tra chính tả và tự động khôi phục phím, bộ gõ giữ nguyên nhiều từ như `clear`, `codex`, `rename` và `your`. Các tổ hợp Telex hợp lệ như `or` vẫn cho ra `ỏ`.
- **Đặt dấu** theo kiểu mới (`hoà`, `tuý`) hoặc kiểu cũ (`hòa`, `túy`). Bạn cũng có thể bật đặt dấu tự do để gõ dấu sau phụ âm cuối.
- **Gõ tắt** cho phép tự tạo các cặp từ viết tắt và nội dung thay thế. Bảng gõ tắt ban đầu để trống.
- **Bảng mã** gồm Unicode (UTF-8), Unicode tổ hợp (NFD), TCVN3 (ABC) và VNI Windows. Nên dùng Unicode (UTF-8) cho ứng dụng hiện đại.

Trong menu IBus, mở **Chế độ gõ** để chọn cách bộ gõ cập nhật văn bản.

| Chế độ | Cách hoạt động |
| --- | --- |
| Hybrid (mặc định) | Gõ trực tiếp, không gạch chân. Tự chọn cách sửa chữ theo khả năng của ứng dụng và môi trường đồ họa. |
| IBus Surrounding Text | Dùng IBus để thay thế văn bản trước con trỏ. Ứng dụng cần hỗ trợ tính năng này. |
| IBus Forward Key | Gửi phím Backspace qua IBus để sửa chữ đã nhập. |
| Preedit | Gạch chân từ đang soạn. Có thể thử chế độ này nếu ứng dụng bị lặp hoặc mất chữ khi gõ trực tiếp. |

## Cài đặt trên Ubuntu

### Cài từ gói .deb

Gói `amd64` được build trên Ubuntu 24.04 LTS. Mở terminal trong thư mục chứa gói rồi chạy:

```bash
sudo apt install ./vuz-unikey_1.0.0_amd64.deb
ibus write-cache
ibus restart
```

Thêm nguồn nhập **Vietnamese → Vuz Unikey** trong **Settings → Keyboard → Input Sources**. Nếu muốn cấp quyền dùng `/dev/uinput` cho chế độ Hybrid, chạy `sudo usermod -aG input "$USER"` rồi đăng xuất và đăng nhập lại. Gói cài sẵn quy tắc udev. Thành viên nhóm `input` cũng có thể đọc sự kiện bàn phím và chuột.

### Cài từ mã nguồn

### 1. Cài các gói cần thiết

Dự án cần trình biên dịch hỗ trợ C++20, CMake, IBus, GTK 3 và các thư viện X11. Cần cài cả thư viện X11 khi biên dịch trên Wayland.

```bash
sudo apt update
sudo apt install git build-essential cmake pkg-config ibus libibus-1.0-dev libgtk-3-dev libx11-dev libxtst-dev
```

### 2. Tải mã nguồn và cài đặt

```bash
git clone https://github.com/VuLeCoder/Vuz-Unikey.git
cd Vuz-Unikey
```

Nếu đã tải mã nguồn, mở terminal trong thư mục chứa `CMakeLists.txt` và bỏ qua hai lệnh trên.

> **Lưu ý về quyền truy cập**
> Script cài đặt thêm tài khoản hiện tại vào nhóm `input` và thiết lập quyền dùng `/dev/uinput` để mô phỏng phím. Nhóm này cũng có thể cấp quyền đọc sự kiện bàn phím và chuột. Thay đổi áp dụng cả trên X11 và Wayland.

Chạy script bằng tài khoản đang đăng nhập. Script sẽ tự yêu cầu mật khẩu `sudo` khi cần.

```bash
bash scripts/install.sh
```

Script biên dịch bản Release, chạy kiểm thử, cài bộ gõ vào hệ thống rồi cập nhật bộ nhớ đệm và khởi động lại IBus.

### 3. Bật Vuz Unikey

1. Nếu tài khoản vừa được thêm vào nhóm `input`, hãy đăng xuất rồi đăng nhập lại để quyền mới có hiệu lực.
2. Mở **Settings → Keyboard → Input Sources** và nhấn **+**.
3. Chọn **Vietnamese → Vuz Unikey**, sau đó nhấn **Add**.
4. Chọn **Vuz Unikey** trên thanh hệ thống hoặc nhấn **Super + Space** để chuyển nguồn nhập.

### 4. Gõ thử và tùy chỉnh

Mở trình soạn thảo văn bản và thử gõ với thiết lập mặc định.

| Phím gõ | Kết quả |
| --- | --- |
| `tieengs` | tiếng |
| `nuowcs` | nước |
| `your code` | your code |
| `or` | ỏ |

Để đổi kiểu gõ, chỉnh cách đặt dấu hoặc thêm từ gõ tắt, mở menu IBus và chọn **Bảng điều khiển Unikey...**. Bạn cũng có thể mở trực tiếp từ terminal bằng lệnh `unikey-ubuntu-gui --settings`.

## Tạo gói .deb

Sau khi cài các gói biên dịch ở trên, cài thêm `dpkg-dev` rồi chạy từ thư mục dự án:

```bash
sudo apt install dpkg-dev
cmake -S . -B build/deb -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr -DVUZ_BUILD_DEB=ON
cmake --build build/deb --parallel
ctest --test-dir build/deb --output-on-failure
cpack --config build/deb/CPackConfig.cmake -B build/deb
```

Gói sẽ nằm trong thư mục `build/deb`.
