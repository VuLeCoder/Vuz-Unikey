# Vuz Unikey

Vuz Unikey là bộ gõ tiếng Việt cho Ubuntu, tích hợp với IBus trên X11 và Wayland, cùng backend Fcitx5 thử nghiệm. Mặc định, bộ gõ dùng **Telex**, bảng mã **Unicode (UTF-8)** và chế độ **Hybrid** để hiển thị chữ trực tiếp, không gạch chân từ đang gõ.

**Phiên bản** 1.0.3 · **Tác giả** VuzLe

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

## Fcitx5 (thử nghiệm)

Backend native Fcitx5 dùng chung core C++20 với IBus. Không cần tắt Fcitx5, chuyển IM framework, cấp quyền nhóm `input` hay sử dụng `/dev/uinput`.

Ubuntu 24.04 LTS, Fcitx5 5.1 trở lên:

```bash
sudo apt install build-essential cmake libfcitx5core-dev libfcitx5utils-dev
cmake -S . -B build/fcitx5 -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr -DVUZ_BUILD_FCITX5=ON \
    -DVUZ_BUILD_IBUS=OFF -DVUZ_BUILD_GUI=OFF
cmake --build build/fcitx5 --parallel
ctest --test-dir build/fcitx5 --output-on-failure
sudo cmake --install build/fcitx5
fcitx5 -rd
```

Mở `fcitx5-configtool`, bỏ chọn **Only Show Current Language** nếu cần, tìm **Vuz Unikey**, thêm vào danh sách input method. Chuyển qua lại với Pinyin/Rime bằng phím chuyển input method hiện có của bạn.

- Mặc định Telex, Unicode NFC. Cấu hình dùng chung tại `${XDG_CONFIG_HOME:-$HOME/.config}/unikey-ubuntu/config.ini`; gõ tắt ở `macros.txt`. Đổi `input_method` thành 0/1/2 tương ứng Telex/VNI/VIQR; chuyển khỏi Vuz Unikey rồi quay lại để nạp cấu hình.
- `output_mode=0` (Hybrid) hoặc `1` dùng Surrounding Text do Fcitx5 cung cấp khi khả dụng; không gửi Backspace giả. Nếu dữ liệu trước con trỏ đã cũ, backend giữ phím gốc và chuyển sang preedit ở từ sau. `output_mode=3` dùng Preedit; `2` cũng dùng Preedit thay vì Forward Key.
- Unicode tổ hợp dùng Preedit; TCVN3/VNI Windows không dùng được với Fcitx5 commit UTF-8, sẽ được chuyển về Unicode. Ứng dụng không hỗ trợ cả surrounding text lẫn preedit sẽ nhận phím gốc.
- Khi cần cài GUI chung, bật `VUZ_BUILD_GUI=ON` và cài `pkg-config libgtk-3-dev`. Cài đặt bằng CMake như trên, không dùng script cài dành cho IBus.

Gỡ addon: kiểm tra `build/fcitx5/install_manifest.txt`, sau đó xóa đúng các file addon/registration đã ghi trong đó và chạy `fcitx5 -rd`. Không cần gỡ Fcitx5.

Backend mới cần kiểm thử thực tế trên GTK, Qt, Chromium, terminal và Wayland/X11. Đặc biệt thử gõ nhanh, chuyển input method, selection, Backspace và phím tắt.

## Cài đặt trên Ubuntu (IBus)

### Cài từ gói .deb

Gói `amd64` được build trên Ubuntu 24.04 LTS. Mở terminal trong thư mục chứa gói rồi chạy:

```bash
sudo apt install ./vuz-unikey_1.0.3_amd64.deb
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
