# Giai đoạn 8 — Chơi Ma Sói trên LAN

Một máy Windows 11 chạy Ubuntu 24.04 WSL 2 và server C. Máy khác chỉ cần trình duyệt. HTTP và WebSocket dùng chung một cổng TCP. Chế độ `make run` vẫn chỉ dành cho máy chủ.

**Chỉ dùng mạng riêng đáng tin cậy và mật khẩu thử riêng cho bài tập.** Bản này dùng HTTP và WS, chưa mã hóa mật khẩu, nội dung chat và vé nối lại trên đường truyền. Dữ liệu mật khẩu đã băm trong SQLite không bảo vệ dữ liệu đang truyền. Không chuyển tiếp cổng trên router ra Internet. Không tắt firewall hoặc đổi mạng công cộng thành Private để vượt hạn chế của trường, cơ quan hay quán cà phê.

## 1. Chọn IP máy chủ trên Windows

Mở PowerShell trên Windows của máy chủ. Dùng thư mục dự án hiện tại hoặc điều chỉnh đường dẫn nếu đã di chuyển dự án.

```powershell
Set-Location 'D:\2026.1\BTL_TH_LTM'
Get-NetConnectionProfile | Format-Table InterfaceAlias,InterfaceIndex,NetworkCategory
Get-NetIPConfiguration | Format-Table InterfaceAlias,IPv4Address,IPv4DefaultGateway
wsl.exe -d Ubuntu-24.04 --exec wslinfo --networking-mode
```

Chọn card Wi-Fi hoặc Ethernet nối vào cùng mạng với người chơi. Bỏ qua VPN và vEthernet của WSL. Ví dụ dưới đây dùng Wi-Fi, IP Windows `192.168.1.25`, cổng `9090`. **Thay IP đó bằng IPv4 thực của máy chủ ở tất cả các bước.** Chỉ dùng IPv4 riêng thuộc 10.0.0.0/8, 172.16.0.0/12 hoặc 192.168.0.0/16. Với Ethernet, thay tên card.

```powershell
$card = 'Wi-Fi'
$ip = (Get-NetIPAddress -InterfaceAlias $card -AddressFamily IPv4 -AddressState Preferred).IPAddress
$port = 9090
$ip
```

Nếu hiện nhiều IP, đặt `$ip` bằng một địa chỉ cụ thể. Nếu mạng của bạn là mạng riêng tin cậy nhưng Windows đang đánh dấu Public, có thể chọn **Settings → Network & internet → Wi-Fi → mạng hiện tại → Network profile type → Private** hoặc dùng lệnh PowerShell quản trị sau. Ghi nhớ profile ban đầu để khôi phục sau buổi thử. [Microsoft mô tả cách đổi profile tại đây](https://learn.microsoft.com/en-us/powershell/module/netconnection/set-netconnectionprofile?view=windowsserver2025-ps).

```powershell
Set-NetConnectionProfile -InterfaceAlias $card -NetworkCategory Private
```

Với kết quả `nat`, làm theo mục 2–6. Nếu máy đã dùng `mirrored`, xem mục 7 thay cho phần chuyển cổng. [Tài liệu mạng Microsoft WSL](https://learn.microsoft.com/en-us/windows/wsl/networking) mô tả sự khác nhau giữa hai chế độ.

## 2. Build và chạy trong Ubuntu

Nếu Ubuntu mới cài, chạy một lần.

```bash
sudo apt update
sudo apt install build-essential python3 iproute2 libssl-dev libjansson-dev libsqlite3-dev libsodium-dev
```

Từ terminal Ubuntu 24.04, chạy các lệnh dưới đây. Thay IP ví dụ bằng giá trị `$ip` vừa xem ở Windows.

```bash
cd /mnt/d/2026.1/BTL_TH_LTM
make -j4
make test-lan
make demo-lan LAN_IP=192.168.1.25 PORT=9090
```

Chọn **một** cách chạy mỗi lần. Giữ terminal mở.

| Lệnh | Mục đích |
|---|---|
| `make demo-lan LAN_IP=192.168.1.25 PORT=9090` | Thử với hai máy. Năm client mẫu tự vào phòng đầu tiên, đồng hồ chạy nhanh. Tài khoản chỉ tồn tại trong RAM. |
| `make run-lan LAN_IP=192.168.1.25 PORT=9090` | Chơi bình thường, một quản trò và 5–10 người chơi. Tài khoản lưu trong `data/users.db`. |
| `MASOI_DB=:memory: make run-lan LAN_IP=192.168.1.25 PORT=9090` | Chơi bằng người thật, dùng tài khoản tạm cho buổi thực hành. |

[scripts/lan.sh](../scripts/lan.sh) lấy IP Linux từ tuyến đến IP Windows. Có thể chỉ rõ `BIND_IP` nếu có nhiều card. Ví dụ `make run-lan LAN_IP=192.168.1.25 BIND_IP=172.29.193.176 PORT=9090` tương đương `./build/server --lan 192.168.1.25 172.29.193.176 9090`. Cả hai listener dùng cùng cổng và cùng bảng 128 kết nối. Không có listener `0.0.0.0`.

Trong terminal Ubuntu thứ hai, kiểm tra `ss -ltn 'sport = :9090'`. Cần thấy `127.0.0.1:9090` và `<IP Linux>:9090`. Địa chỉ sau chữ `bind` là đích TCP trong WSL. Địa chỉ sau chữ `LAN` là URL để chia sẻ sau khi cấu hình Windows.

## 3. Chuyển cổng và mở Windows Firewall ở chế độ NAT

Trên máy chủ, mở **PowerShell bằng Run as administrator** với cùng tài khoản Windows đã cài Ubuntu. Khi mở cửa sổ mới, khai báo lại biến.

```powershell
Set-Location 'D:\2026.1\BTL_TH_LTM'
$ip = '192.168.1.25'
$port = 9090
.\scripts\lan.ps1 -Action Check -LanIP $ip -Port $port
```

Kiểm tra `HTTP backend ready: True` và profile `Private`. Nếu chưa đúng, xử lý theo mục 6 trước khi mở cổng.

```powershell
.\scripts\lan.ps1 -Action Enable -LanIP $ip -Port $port -WhatIf
.\scripts\lan.ps1 -Action Enable -LanIP $ip -Port $port
.\scripts\lan.ps1 -Action Check -LanIP $ip -Port $port
netsh interface portproxy show v4tov4
```

[lan.ps1](../scripts/lan.ps1) xác định đích WSL qua `ip route get`. Script dùng [netsh interface portproxy](https://learn.microsoft.com/en-us/windows-server/administration/windows-commands/netsh-interface) để chuyển TCP từ đúng IPv4 Windows sang IP Linux cùng cổng. [Quy tắc Windows Firewall](https://learn.microsoft.com/en-us/powershell/module/netsecurity/new-netfirewallrule?view=windowsserver2025-ps) chỉ cho phép TCP vào địa chỉ, card và cổng đã chọn, profile Private, nguồn LocalSubnet. Script không đổi profile, không ghi đè ánh xạ cũ và không mở cổng router. Nếu tên bản phân phối khác, thêm `-Distro TenUbuntu` cho Check và Enable.

**Nếu không dùng được script**, có thể cấu hình NAT thủ công thay cho Enable. Đầu tiên xác nhận server đang chạy, profile Private và không có ánh xạ hay dịch vụ khác trên địa chỉ/cổng này. Dùng đúng IP `bind` server in ra. Không chạy chồng hai phương pháp.

```powershell
$card = 'Wi-Fi'
$wslIP = '172.29.193.176'
netsh interface portproxy show v4tov4
Get-NetTCPConnection -LocalPort $port -State Listen -ErrorAction SilentlyContinue
netsh interface portproxy add v4tov4 listenaddress=$ip listenport=$port connectaddress=$wslIP connectport=$port
New-NetFirewallRule -Name "IT4062-Manual-$ip-$port" -DisplayName "Ma Soi LAN $port" -Direction Inbound -Action Allow -Protocol TCP -LocalAddress $ip -LocalPort $port -RemoteAddress LocalSubnet -InterfaceAlias $card -Profile Private
```

## 4. Kiểm thử từ hai máy tính

1. Trên máy chủ, mở `http://localhost:9090/` để tạo phòng. Với demo, đợi năm client vào. Mở thêm `http://192.168.1.25:9090/` trên máy chủ để thử đường chuyển cổng.
2. Tại **máy thứ hai**, có thể chạy `Test-NetConnection 192.168.1.25 -Port 9090` trong PowerShell. Cần thấy `TcpTestSucceeded : True`. Luôn thay IP ví dụ bằng IP máy chủ.
3. Mở `http://192.168.1.25:9090/test.html` trên máy thứ hai. Kiểm tra WebSocket dùng cùng IP và cổng, sau đó gửi tin thử. DevTools → Network → WS hiển thị `101` và `hello`. Dùng `http://`, không dùng localhost của máy thứ hai.
4. Mở `http://192.168.1.25:9090/`, đăng ký tài khoản **khác** rồi vào cùng phòng. Hai bên phải thấy cùng mã phòng, ghế và tin nhắn. Tài khoản trùng sẽ thay thế phiên cũ.
5. Bấm **Bắt đầu ván** ở máy chủ. Người chơi thấy vai riêng, quản trò chỉ quan sát. Kiểm tra đồng hồ, thảo luận và bỏ phiếu. Thử ngắt rồi bật lại Wi-Fi máy khách trong lúc chơi, giữ nguyên tab để thử tự nối. Tải lại trang cần đăng nhập lại.

## 5. Dừng và gỡ cấu hình

Dùng PowerShell quản trị, đúng IP và cổng lúc **mở**. Nếu đã dùng script, chạy lệnh sau ngay cả khi IP Windows đã đổi.

```powershell
.\scripts\lan.ps1 -Action Disable -LanIP $ip -Port $port
netsh interface portproxy show v4tov4
```

Nếu đã cấu hình **thủ công**, chỉ gỡ đúng cặp do mình tạo bằng hai lệnh sau.

```powershell
netsh interface portproxy delete v4tov4 listenaddress=$ip listenport=$port
Remove-NetFirewallRule -Name "IT4062-Manual-$ip-$port"
```

Dừng server bằng Ctrl+C trong Ubuntu. Ctrl+C không tự xóa quy tắc Windows. Nếu trước đó bạn tạm đổi chính mạng này từ Public sang Private, có thể khôi phục bằng `Set-NetConnectionProfile -InterfaceAlias 'Wi-Fi' -NetworkCategory Public` khi vẫn nối vào mạng đó. Không dùng `portproxy reset` vì sẽ xóa cả cấu hình của ứng dụng khác.

## 6. Khoanh vùng lỗi

| Triệu chứng | Kiểm tra |
|---|---|
| Localhost chạy, Check báo backend False | Kiểm tra IP `bind` và cổng bằng `ss`. Dùng đúng `LAN_IP` của card Windows. Nếu Ubuntu bật UFW, xem quy tắc và chỉ cho phép TCP từ IP gateway phía Windows của mạng WSL đến cổng game khi cần. |
| Windows trả 403 khi mở thẳng IP WSL | Đúng với thiết kế. Browser phải dùng IP Windows đã khai báo để `Host` và `Origin` khớp. |
| Backend True nhưng URL Windows không mở | Xem `netsh interface portproxy show v4tov4` và `Get-Service iphlpsvc`. Sau khi WSL hoặc DHCP đổi IP, Disable cấu hình cũ, chạy lại server, rồi Enable với IP mới. |
| Máy chủ mở được URL LAN, máy khách không vào được | Kiểm tra cùng mạng con, profile Private, đúng card, firewall, VPN và chế độ tách thiết bị AP/client isolation. Mạng khách hoặc mạng trường có thể cấm kết nối ngang. Dùng router riêng cho phép các máy liên lạc. |
| Trang tải nhưng WS không kết nối | Kiểm tra `/test.html`, URL, cổng và Origin. Không mở HTML qua file hoặc Live Server. Không phát tán ảnh DevTools chứa mật khẩu hay vé nối lại. |
| Địa chỉ hoặc cổng bận | Dừng bản demo cũ hoặc chọn cổng khác, chẳng hạn 9091, ở cả WSL, PowerShell và trình duyệt. Không xóa quy tắc của ứng dụng khác. |

## 7. Máy đang dùng mirrored

Windows 11 với WSL ở chế độ mirrored có thể nhận kết nối LAN trực tiếp. Không chạy script NAT. Giữ nguyên cấu hình WSL đang có. Dùng `ip -4 addr` xác nhận địa chỉ LAN có trên Linux, sau đó đặt `BIND_IP` bằng `LAN_IP`. Nếu cần, kiểm tra [Hyper-V Firewall](https://learn.microsoft.com/en-us/windows/security/operating-system-security/network-security/windows-firewall/hyper-v-firewall) và thêm [quy tắc riêng cho WSL](https://learn.microsoft.com/en-us/powershell/module/netsecurity/new-netfirewallhypervrule?view=windowsserver2025-ps) ở PowerShell quản trị. Ví dụ sau chỉ cho phép một IP người chơi trên mạng Private. Thay hai IP và cổng theo thực tế.

```powershell
$creator = '{40E0AC32-46A5-438A-A0B2-2B479E8F2E90}'
New-NetFirewallHyperVRule -Name IT4062-Mirrored -DisplayName 'Ma Soi LAN' -Direction Inbound -Action Allow -VMCreatorId $creator -Protocol TCP -LocalAddresses 192.168.1.25 -LocalPorts 9090 -RemoteAddresses 192.168.1.30 -Profiles Private
```

Khi kết thúc, gỡ quy tắc mình đã tạo bằng `Remove-NetFirewallHyperVRule -Name IT4062-Mirrored`. Máy phát triển của dự án đang dùng NAT, chưa kiểm tra trực tiếp chế độ mirrored.

## 8. Phạm vi kiểm thử tự động

`make test-lan` khởi động hai listener trên `127.0.0.1` và `127.0.0.2` với IP Windows giả lập. Bài test kiểm tra địa chỉ sai, Host và Origin, kết nối quản trò cục bộ và năm người chơi đi qua listener LAN, chat và phân vai. `make -j4 test` chạy tất cả các nhóm kiểm thử. Các bài này không tác động đến quy tắc mạng và không thể xác nhận router hay firewall cho phép máy thứ hai.
