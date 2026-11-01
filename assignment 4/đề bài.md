# BÀI TẬP 4: LẬP TRÌNH MẠNG VỚI UDP SOCKET

---

## 1. Yêu Cầu Chung & Quy Định Nộp Bài

* **Hạn nộp:** Cuối buổi học hiện tại (điểm cộng cho sinh viên nộp bài đúng và sớm nhất).
* **Yêu cầu nộp bài:**
  * Tạo `Makefile` để biên dịch: Tên file thực thi sau khi biên dịch phải là `server` và `client`.
  * Đóng gói tất cả file mã nguồn và `Makefile` vào một file nén theo định dạng:
    * `HotenSV_MSSV_HW4.zip` *(Ví dụ: `NguyenVanA_20161234_HW4.zip`)*
  * Nộp bài theo đúng quy định.

---

## 2. Yêu Cầu Chức Năng Ứng Dụng

Tạo ứng dụng truyền thông qua mạng sử dụng **UDP Socket** với các yêu cầu cụ thể:

### Phía Server
* Chạy ở số hiệu cổng bất kỳ truyền qua tham số dòng lệnh:
  ```bash
  ./server PortNumber
  # Ví dụ: ./server 5500
  ```
* Kiểm tra tính hợp lệ của xâu nhận được:
  * Nếu xâu chứa ký tự **không phải chữ cái hoặc chữ số** (chứa khoảng trắng, ký tự đặc biệt...), gửi lại thông báo lỗi cho client.
  * **Lưu ý:** Không hiển thị kết quả các xâu lỗi này trên màn hình server.
* Tiếp nhận và chuyển tiếp thông điệp hợp lệ từ client này tới client còn lại (tối đa 2 client đồng thời).

### Phía Client
* Kết nối tới server qua tham số dòng lệnh gồm IP và Port:
  ```bash
  ./client IPAddress PortNumber
  # Ví dụ: ./client 127.0.0.1 5500
  ```
* Cho phép người dùng nhập xâu bất kỳ từ bàn phím và gửi lên server.
* Nhận và hiển thị nội dung gửi từ client khác thông qua server.
* Lặp lại chức năng liên tục cho tới khi người dùng nhập xâu `@` hoặc `#` để kết thúc chương trình.

---

## 3. Bảng Tổng Hợp Đầu Vào & Đầu Ra (Test Cases / Scenarios)

### 3.1. Phía Server (`./server <PortNumber>`)

| STT | Kịch bản / Tình huống | Đầu vào (Input) | Hiển thị phía Server (Console Output) | Phản hồi mạng / Chuyển tiếp (Network Action) |
|:---:|---|---|---|---|
| **1** | Khởi động Server | `./server 5500` | Banner: `[Server] UDP Server is running on port 5500...` | *None* |
| **2** | Tham số dòng lệnh không hợp lệ / Thiếu tham số | `./server`<br>`./server abc`<br>`./server 99999` | `Usage: ./server <PortNumber>`<br>`Error: Invalid port number ...` *(Exit code != 0)* | *None* |
| **3** | Client 1 kết nối | Gói tin khởi tạo UDP từ `127.0.0.1:50001` | `[Server] Client 1 connected from 127.0.0.1:50001` | *None* |
| **4** | Client 2 kết nối | Gói tin khởi tạo UDP từ `127.0.0.1:60089` | `[Server] Client 2 connected from 127.0.0.1:60089` | *None* |
| **5** | Nhận chuỗi hợp lệ (chỉ gồm chữ cái và chữ số) | Từ Client 1 (`127.0.0.1:50001`):<br>`Hello123` | **Hiển thị trên server:**<br>`[Client 1 (127.0.0.1:50001)]: Hello123` | **Chuyển tiếp tới Client 2:**<br>`[127.0.0.1:50001]: Hello123` |
| **6** | Nhận chuỗi không hợp lệ (chứa khoảng trắng, ký tự đặc biệt) | Từ Client 1:<br>`hello world` hoặc `Test!@#` | **KHÔNG HIỂN THỊ TRÊN SERVER** *(Tuân thủ nghiêm ngặt yêu cầu đề bài)* | **Gửi lại lỗi cho Client 1:**<br>`Error: String contains invalid characters! Only alphanumeric characters are allowed.` |
| **7** | Client ngắt kết nối (`@` hoặc `#`) | Từ Client 1:<br>`@` hoặc `#` | `[Server] Client 1 (127.0.0.1:50001) disconnected (exit token '@').`<br>*(Slot kết nối được giải phóng)* | *None* |
| **8** | Client thứ 3 cố gắng kết nối khi đã đầy (đủ 2 client) | Từ `127.0.0.1:65000` | *None* | **Phản hồi từ chối cho Client 3:**<br>`Error: Server is full (maximum 2 clients reached).` |

---

### 3.2. Phía Client (`./client <IPAddress> <PortNumber>`)

| STT | Kịch bản / Tình huống | Thao tác người dùng / Gói tin đến | Màn hình Client hiển thị (Console Output) | Gửi đi qua mạng (Network Action) |
|:---:|---|---|---|---|
| **1** | Khởi động Client | Chạy lệnh CLI:<br>`./client 127.0.0.1 5500` | `Connected to server 127.0.0.1 at port 5500`<br>`[You]: ` | Gửi connect token:<br>`__CONNECT__` |
| **2** | Nhập chuỗi ký tự hợp lệ | Người dùng nhập: `Hi2026` + Enter | `[You]: ` | Gửi chuỗi: `Hi2026` |
| **3** | Nhận tin nhắn từ Client khác | Gói tin UDP gửi từ Server:<br>`[127.0.0.1:60089]: Hi` | `[127.0.0.1:60089]: Hi`<br>`[You]: ` | *None* |
| **4** | Nhập chuỗi không hợp lệ | Người dùng nhập: `hello world` + Enter | `Error: String contains invalid characters! Only alphanumeric characters are allowed.`<br>`[You]: ` | Gửi chuỗi: `hello world` |
| **5** | Dòng trống / Chỉ bấm Enter | Người dùng bấm Enter trực tiếp | `[You]: ` | *None* |
| **6** | Thoát ứng dụng với `@` hoặc `#` | Người dùng nhập: `@` hoặc `#` + Enter | Chương trình kết thúc sạch *(exit code 0)* | Gửi token thoát: `@` hoặc `#` |

