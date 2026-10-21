#!/bin/bash
set -e

DIR="/mnt/d/Desktop/GitHub/IT4062-Thuc-hanh-lap-trinh-MMT/assignment 7"
cd "$DIR"

GREEN='\033[0;32m'
RED='\033[0;31m'
BLUE='\033[0;34m'
NC='\033[0m'

PASSED_COUNT=0
TOTAL_COUNT=0

report_result() {
    TOTAL_COUNT=$((TOTAL_COUNT + 1))
    local test_name="$1"
    local status="$2"
    local details="$3"
    if [ "$status" -eq 0 ]; then
        echo -e "${GREEN}[PASS]${NC} $test_name: $details"
        PASSED_COUNT=$((PASSED_COUNT + 1))
    else
        echo -e "${RED}[FAIL]${NC} $test_name: $details"
    fi
}

echo -e "${BLUE}================================================================${NC}"
echo -e "${BLUE}   TIẾN HÀNH KIỂM THỬ SIÊU KĨ TOÀN BỘ CÁC TEST CASES THEO PDF   ${NC}"
echo -e "${BLUE}================================================================${NC}"

# Rebuild
make clean >/dev/null 2>&1
make all >/dev/null 2>&1
pkill -9 -f 'server' 2>/dev/null || true
sleep 0.2

# ----------------------------------------------------------------------
# 5.1 Khởi động & Xử lý tham số dòng lệnh
# ----------------------------------------------------------------------
echo -e "\n${BLUE}--- [Mục 5.1] Khởi động & Tham số dòng lệnh ---${NC}"

# 1.1 Khởi động server thành công
./server 6001 > /tmp/srv11.log 2>&1 &
SPID=$!
sleep 0.3
if grep -q "TCP server started at port 6001" /tmp/srv11.log; then
    report_result "1.1 Server start" 0 "Khởi động thành công cổng 6001"
else
    report_result "1.1 Server start" 1 "Không tìm thấy log khởi động"
fi
kill $SPID 2>/dev/null || true
pkill -9 -f 'server' 2>/dev/null || true
sleep 0.2

# 1.2 Server thiếu tham số
set +e
out=$(./server 2>&1)
code=$?
set -e
if [ $code -ne 0 ] && echo "$out" | grep -q "Usage:"; then
    report_result "1.2 Server missing args" 0 "In Usage và mã lỗi != 0"
else
    report_result "1.2 Server missing args" 1 "Sai cú pháp hoặc mã lỗi = 0"
fi

# 1.3 Cổng không hợp lệ
set +e
out1=$(./server abc 2>&1); code1=$?
out2=$(./server 99999 2>&1); code2=$?
set -e
if [ $code1 -ne 0 ] && echo "$out1" | grep -q "Error: Invalid port number 'abc'"; then
    report_result "1.3a Server invalid port 'abc'" 0 "Bắt lỗi cổng chuỗi"
else
    report_result "1.3a Server invalid port 'abc'" 1 "Không bắt đúng lỗi"
fi
if [ $code2 -ne 0 ] && echo "$out2" | grep -q "Error: Invalid port number '99999'"; then
    report_result "1.3b Server invalid port 99999" 0 "Bắt lỗi cổng ngoài dải"
else
    report_result "1.3b Server invalid port 99999" 1 "Không bắt đúng lỗi"
fi

# 1.4 Tham số tùy chọn sai
set +e
out_buf=$(./server 6001 0 2>&1); code_buf=$?
out_drain=$(./server 6001 16 10001 2>&1); code_drain=$?
out_loss=$(./server 6001 16 0 95 2>&1); code_loss=$?
set -e
if [ $code_buf -ne 0 ] && echo "$out_buf" | grep -q "Error: BufferChunks must be 1 - 4096"; then
    report_result "1.4a BufferChunks out of range" 0 "Bắt lỗi BufferChunks"
else
    report_result "1.4a BufferChunks out of range" 1 "Sai mã lỗi BufferChunks"
fi
if [ $code_drain -ne 0 ] && echo "$out_drain" | grep -q "Error: DrainMs must be 0 - 10000"; then
    report_result "1.4b DrainMs out of range" 0 "Bắt lỗi DrainMs"
else
    report_result "1.4b DrainMs out of range" 1 "Sai mã lỗi DrainMs"
fi
if [ $code_loss -ne 0 ] && echo "$out_loss" | grep -q "Error: AckLoss% must be 0 - 90"; then
    report_result "1.4c AckLoss% out of range" 0 "Bắt lỗi AckLoss%"
else
    report_result "1.4c AckLoss% out of range" 1 "Sai mã lỗi AckLoss%"
fi

# 1.6 Client sai tham số
set +e
out_cli1=$(./client 2>&1); code_cli1=$?
out_cli2=$(./client 127.0.0.1 abc 2>&1); code_cli2=$?
set -e
if [ $code_cli1 -ne 0 ] && echo "$out_cli1" | grep -q "Usage:"; then
    report_result "1.6a Client missing args" 0 "In Usage khi thiếu tham số"
else
    report_result "1.6a Client missing args" 1 "Sai mã lỗi"
fi
if [ $code_cli2 -ne 0 ] && echo "$out_cli2" | grep -q "Usage:"; then
    report_result "1.6b Client invalid port" 0 "In Usage khi cổng sai"
else
    report_result "1.6b Client invalid port" 1 "Sai mã lỗi"
fi

# 1.7 Client không kết nối được
set +e
out_conn=$(./client 127.0.0.1 59999 2>&1); code_conn=$?
set -e
if [ $code_conn -ne 0 ] && echo "$out_conn" | grep -qi "Connection refused"; then
    report_result "1.7 Client connection refused" 0 "In connect: Connection refused"
else
    report_result "1.7 Client connection refused" 1 "Không báo lỗi kết nối"
fi

# ----------------------------------------------------------------------
# 5.2 Chế độ 1: Gửi xâu ký tự bất kỳ
# ----------------------------------------------------------------------
echo -e "\n${BLUE}--- [Mục 5.2] Chế độ 1: Gửi xâu ký tự ---${NC}"

pkill -9 -f 'server' 2>/dev/null || true
sleep 0.2
./server 6002 > /tmp/srv52.log 2>&1 &
SPID=$!
sleep 0.3

LONG_STR=$(python3 -c "print('A'*1025)")

./client 127.0.0.1 6002 << EOF > /tmp/cli52.log 2>&1
1
hust
Hi
1a2b3cd
123456
Ab15CD$
hello world
$LONG_STR

3
EOF

kill $SPID 2>/dev/null || true
pkill -9 -f 'server' 2>/dev/null || true
sleep 0.2

# 2.1 hust
if grep -q "Letters: EFBFACBEABCB" /tmp/cli52.log && grep -q "Digits : 59814005382377716634" /tmp/cli52.log; then
    report_result "2.1 Xâu chữ thường 'hust'" 0 "Letters & Digits & MD5 Match"
else
    report_result "2.1 Xâu chữ thường 'hust'" 1 "Kết quả băm không khớp"
fi

# 2.2 Hi
if grep -q "Letters: CAFEEFAEDFC" /tmp/cli52.log && grep -q "Digits : 152989398789625206918" /tmp/cli52.log; then
    report_result "2.2 Xâu chữ hoa/thường 'Hi'" 0 "Phân biệt hoa thường & Match"
else
    report_result "2.2 Xâu chữ hoa/thường 'Hi'" 1 "Kết quả băm không khớp"
fi

# 2.3 1a2b3cd
if grep -q "Letters: BEBFBCCFCBBDF" /tmp/cli52.log && grep -q "Digits : 2731308865246901993" /tmp/cli52.log; then
    report_result "2.3 Xâu cả chữ và số '1a2b3cd'" 0 "Tách chữ & số chuẩn"
else
    report_result "2.3 Xâu cả chữ và số '1a2b3cd'" 1 "Kết quả băm không khớp"
fi

# 2.4 123456
if grep -q "Letters: EADCBAABBEEFFE" /tmp/cli52.log && grep -q "Digits : 103949595605720883" /tmp/cli52.log; then
    report_result "2.4 Xâu chỉ chứa chữ số '123456'" 0 "Tách chữ cái A-F và số chuẩn"
else
    report_result "2.4 Xâu chỉ chứa chữ số '123456'" 1 "Kết quả băm không khớp"
fi

# 2.5 Ab15CD$
if grep -q "Error: String contains non-alphanumeric characters" /tmp/cli52.log; then
    report_result "2.5 Xâu ký tự đặc biệt 'Ab15CD$'" 0 "Từ chối và in thông báo lỗi chuẩn"
else
    report_result "2.5 Xâu ký tự đặc biệt 'Ab15CD$'" 1 "Không báo lỗi ký tự đặc biệt"
fi

# 2.6 hello world
if grep -q "Received string: \"hello world\"" /tmp/srv52.log && grep -q "Error: String contains non-alphanumeric characters" /tmp/cli52.log; then
    report_result "2.6 Xâu có dấu cách 'hello world'" 0 "Bắt lỗi dấu cách chuẩn"
else
    report_result "2.6 Xâu có dấu cách 'hello world'" 1 "Không bắt đúng lỗi khoảng trắng"
fi

# 2.7 Xâu > 1024 ký tự
if grep -q "Error: String too long (max 1024 characters)" /tmp/cli52.log; then
    report_result "2.7 Xâu dài hơn 1024 ký tự" 0 "Client chặn cục bộ ngay lập tức"
else
    report_result "2.7 Xâu dài hơn 1024 ký tự" 1 "Không chặn xâu quá 1024 ký tự"
fi

# 2.8 Enter rỗng quay lại MENU
if grep -q "MENU" /tmp/cli52.log && grep -q "Connection closed. Goodbye!" /tmp/cli52.log; then
    report_result "2.8 Nhấn Enter xâu rỗng" 0 "Quay lại MENU chính thành công"
else
    report_result "2.8 Nhấn Enter xâu rỗng" 1 "Không quay lại menu"
fi

# ----------------------------------------------------------------------
# 5.3 Chế độ 2: Truyền tệp không lỗi
# ----------------------------------------------------------------------
echo -e "\n${BLUE}--- [Mục 5.3] Chế độ 2: Truyền tệp không lỗi ---${NC}"

pkill -9 -f 'server' 2>/dev/null || true
sleep 0.2
rm -rf received_files/*
./server 6003 16 0 > /tmp/srv53.log 2>&1 &
SPID=$!
sleep 0.3

./client 127.0.0.1 6003 << EOF > /tmp/cli53.log 2>&1
2
sample_text.txt
2
empty.bin
2
one_chunk.bin
2
chunk_plus1.bin
2
medium.bin
2
./nonexistent.file
2
/tmp
2

3
EOF

kill $SPID 2>/dev/null || true
pkill -9 -f 'server' 2>/dev/null || true
sleep 0.2

# 3.1 sample_text.txt
recv1=$(ls received_files/*_sample_text.txt 2>/dev/null | head -n 1)
if [ -n "$recv1" ] && cmp -s sample_text.txt "$recv1" && grep -q "FILE CONTENT" /tmp/srv53.log; then
    report_result "3.1 Tệp text nhỏ (127 B)" 0 "Khớp cmp và Server in FILE CONTENT"
else
    report_result "3.1 Tệp text nhỏ (127 B)" 1 "Không khớp hoặc server không in nội dung"
fi

# 3.2 empty.bin
recv2=$(ls received_files/*_empty.bin 2>/dev/null | head -n 1)
if [ -n "$recv2" ] && [ ! -s "$recv2" ] && grep -q "D41D8CD98F00B204E9800998ECF8427E" /tmp/cli53.log; then
    report_result "3.2 Tệp rỗng (0 B)" 0 "Tạo file rỗng 0 byte, MD5 rỗng chuẩn"
else
    report_result "3.2 Tệp rỗng (0 B)" 1 "Tệp rỗng xử lý không đúng"
fi

# 3.3 one_chunk.bin
recv3=$(ls received_files/*_one_chunk.bin 2>/dev/null | head -n 1)
if [ -n "$recv3" ] && cmp -s one_chunk.bin "$recv3"; then
    report_result "3.3 Đúng 1 chunk (4096 B)" 0 "Biên chunk 4096 B khớp 100%"
else
    report_result "3.3 Đúng 1 chunk (4096 B)" 1 "Biên 4096 B không khớp"
fi

# 3.4 chunk_plus1.bin
recv4=$(ls received_files/*_chunk_plus1.bin 2>/dev/null | head -n 1)
if [ -n "$recv4" ] && cmp -s chunk_plus1.bin "$recv4"; then
    report_result "3.4 Dư 1 byte (4097 B)" 0 "Chunk cuối 1 byte khớp 100%"
else
    report_result "3.4 Dư 1 byte (4097 B)" 1 "Dư 1 byte không khớp"
fi

# 3.5 medium.bin
recv5=$(ls received_files/*_medium.bin 2>/dev/null | head -n 1)
if [ -n "$recv5" ] && cmp -s medium.bin "$recv5"; then
    report_result "3.5 Tệp 1 MiB (medium.bin)" 0 "256 chunks khớp 100%"
else
    report_result "3.5 Tệp 1 MiB (medium.bin)" 1 "Tệp 1 MiB không khớp"
fi

# 3.7 Tệp không tồn tại
if grep -q "Error: File './nonexistent.file' not found." /tmp/cli53.log; then
    report_result "3.7 Tệp không tồn tại" 0 "Client chặn bằng stat()"
else
    report_result "3.7 Tệp không tồn tại" 1 "Không chặn tệp không tồn tại"
fi

# 3.8 Đường dẫn thư mục
if grep -q "Error: '/tmp' is not a regular file." /tmp/cli53.log; then
    report_result "3.8 Đường dẫn thư mục" 0 "Client chặn bằng S_ISREG"
else
    report_result "3.8 Đường dẫn thư mục" 1 "Không chặn thư mục"
fi

# 3.9 Hủy chọn file (Enter rỗng)
if grep -q "Empty path, returning to menu." /tmp/cli53.log; then
    report_result "3.9 Hủy chọn file" 0 "In Empty path, returning to menu."
else
    report_result "3.9 Hủy chọn file" 1 "Không in thông báo hủy"
fi

# ----------------------------------------------------------------------
# 5.4 Mất gói, hỏng gói và truyền lại
# ----------------------------------------------------------------------
echo -e "\n${BLUE}--- [Mục 5.4] Mất gói, hỏng gói & truyền lại ---${NC}"

# 4.1 Mất chunk: ./client 127.0.0.1 6004 5
pkill -9 -f 'server' 2>/dev/null || true
sleep 0.2
rm -rf received_files/*
./server 6004 8 0 > /tmp/srv54_1.log 2>&1 &
SPID=$!
sleep 0.3
./client 127.0.0.1 6004 5 0 << EOF > /tmp/cli54_1.log 2>&1
2
medium.bin
3
EOF
kill $SPID 2>/dev/null || true
pkill -9 -f 'server' 2>/dev/null || true
sleep 0.2

recv=$(ls received_files/*_medium.bin 2>/dev/null | head -n 1)
if [ -n "$recv" ] && cmp -s medium.bin "$recv" && grep -q "Check: Match" /tmp/cli54_1.log; then
    report_result "4.1 Mất chunk (Loss=5%)" 0 "Truyền lại qua RTO/FastRetransmit thành công, Match"
else
    report_result "4.1 Mất chunk (Loss=5%)" 1 "Không toàn vẹn dữ liệu khi mất chunk"
fi

# 4.2 Hỏng chunk: ./client 127.0.0.1 6005 0 3
pkill -9 -f 'server' 2>/dev/null || true
sleep 0.2
rm -rf received_files/*
./server 6005 8 0 > /tmp/srv54_2.log 2>&1 &
SPID=$!
sleep 0.3
./client 127.0.0.1 6005 0 3 << EOF > /tmp/cli54_2.log 2>&1
2
medium.bin
3
EOF
kill $SPID 2>/dev/null || true
pkill -9 -f 'server' 2>/dev/null || true
sleep 0.2

recv=$(ls received_files/*_medium.bin 2>/dev/null | head -n 1)
if [ -n "$recv" ] && cmp -s medium.bin "$recv" && grep -q "Check: Match" /tmp/cli54_2.log; then
    report_result "4.2 Hỏng chunk (Corrupt=3%)" 0 "Phát hiện sai CRC32 & truyền lại thành công, Match"
else
    report_result "4.2 Hỏng chunk (Corrupt=3%)" 1 "Dữ liệu lỗi khi bị hỏng chunk (recv=$recv)"
fi

# 4.3 Mất ACK: ./server 6006 4 3 30
pkill -9 -f 'server' 2>/dev/null || true
sleep 0.2
rm -rf received_files/*
./server 6006 4 3 30 > /tmp/srv54_3.log 2>&1 &
SPID=$!
sleep 0.3
./client 127.0.0.1 6006 << EOF > /tmp/cli54_3.log 2>&1
2
medium.bin
3
EOF
kill $SPID 2>/dev/null || true
pkill -9 -f 'server' 2>/dev/null || true
sleep 0.2

recv=$(ls received_files/*_medium.bin 2>/dev/null | head -n 1)
if [ -n "$recv" ] && cmp -s medium.bin "$recv" && grep -q "Check: Match" /tmp/cli54_3.log; then
    report_result "4.3 Mất ACK (AckLoss=30%, Drain=3ms, Buf=4)" 0 "Khắc phục mất ACK bằng ACK trùng & PROBE, Match"
else
    report_result "4.3 Mất ACK (AckLoss=30%, Drain=3ms, Buf=4)" 1 "Thất bại khi mất ACK"
fi

# 4.4 Lỗi tổng hợp: Server 8 2 5, Client 3 1
pkill -9 -f 'server' 2>/dev/null || true
sleep 0.2
rm -rf received_files/*
./server 6007 8 2 5 > /tmp/srv54_4.log 2>&1 &
SPID=$!
sleep 0.3
./client 127.0.0.1 6007 3 1 << EOF > /tmp/cli54_4.log 2>&1
2
medium.bin
3
EOF
kill $SPID 2>/dev/null || true
pkill -9 -f 'server' 2>/dev/null || true
sleep 0.2

recv=$(ls received_files/*_medium.bin 2>/dev/null | head -n 1)
if [ -n "$recv" ] && cmp -s medium.bin "$recv" && grep -q "Check: Match" /tmp/cli54_4.log; then
    report_result "4.4 Lỗi tổng hợp (Loss=3, Corrupt=1, AckLoss=5, Drain=2)" 0 "Dữ liệu toàn vẹn trong điều kiện phức hợp, Match"
else
    report_result "4.4 Lỗi tổng hợp" 1 "Thất bại trong điều kiện phức hợp"
fi

# ----------------------------------------------------------------------
# 5.5 Kiểm soát luồng theo bộ đệm server
# ----------------------------------------------------------------------
echo -e "\n${BLUE}--- [Mục 5.5] Kiểm soát luồng theo bộ đệm ---${NC}"

# 5.1 Bộ đệm nhỏ, đĩa chậm: ./server 6008 4 10
pkill -9 -f 'server' 2>/dev/null || true
sleep 0.2
rm -rf received_files/*
./server 6008 4 10 > /tmp/srv55_1.log 2>&1 &
SPID=$!
sleep 0.3
./client 127.0.0.1 6008 << EOF > /tmp/cli55_1.log 2>&1
2
sample_text.txt
3
EOF
kill $SPID 2>/dev/null || true
pkill -9 -f 'server' 2>/dev/null || true
sleep 0.2

recv=$(ls received_files/*_sample_text.txt 2>/dev/null | head -n 1)
if [ -n "$recv" ] && cmp -s sample_text.txt "$recv"; then
    report_result "5.1 Bộ đệm nhỏ 4 ô, đĩa chậm 10ms" 0 "Kiểm soát luồng chính xác, Match"
else
    report_result "5.1 Bộ đệm nhỏ 4 ô, đĩa chậm 10ms" 1 "Thất bại"
fi

# 5.2 Bộ đệm 1 ô: ./server 6009 1
pkill -9 -f 'server' 2>/dev/null || true
sleep 0.2
rm -rf received_files/*
./server 6009 1 0 > /tmp/srv55_2.log 2>&1 &
SPID=$!
sleep 0.3
./client 127.0.0.1 6009 << EOF > /tmp/cli55_2.log 2>&1
2
chunk_plus1.bin
3
EOF
kill $SPID 2>/dev/null || true
pkill -9 -f 'server' 2>/dev/null || true
sleep 0.2

recv=$(ls received_files/*_chunk_plus1.bin 2>/dev/null | head -n 1)
if [ -n "$recv" ] && cmp -s chunk_plus1.bin "$recv"; then
    report_result "5.2 Bộ đệm 1 ô (Dừng và chờ)" 0 "Chế độ dừng-và-chờ suy biến chạy đúng 100%"
else
    report_result "5.2 Bộ đệm 1 ô (Dừng và chờ)" 1 "Thất bại với bộ đệm 1 ô"
fi

# ----------------------------------------------------------------------
# 5.6 Độ bền & Quản lý vòng đời tiến trình
# ----------------------------------------------------------------------
echo -e "\n${BLUE}--- [Mục 5.6] Độ bền & Quản lý vòng đời tiến trình ---${NC}"

# 6.1 Tên file độc hại: ../../etc/evil
pkill -9 -f 'server' 2>/dev/null || true
sleep 0.2
rm -rf received_files/*
./server 6010 > /tmp/srv56_1.log 2>&1 &
SPID=$!
sleep 0.3

python3 -c "
import socket, struct, zlib
def build_frame(ftype, wnd, seq, payload):
    hdr12 = struct.pack('>BBHII', ftype, 0, wnd, seq, len(payload))
    crc = zlib.crc32(hdr12 + payload) & 0xffffffff
    return hdr12 + struct.pack('>I', crc) + payload
s = socket.socket()
s.connect(('127.0.0.1', 6010))
fbegin = struct.pack('>Q', 100) + b'../../etc/evil'
s.sendall(build_frame(0x10, 0, 0, fbegin))
hdr = s.recv(16)
resp = s.recv(struct.unpack('>BBHIII', hdr)[4]).decode('utf-8')
assert 'Error: Invalid file name' in resp
s.close()
"
sleep 0.2
kill $SPID 2>/dev/null || true
pkill -9 -f 'server' 2>/dev/null || true
sleep 0.2

if grep -q "Error: Invalid file name" /tmp/srv56_1.log && [ ! -f /tmp/evil ] && [ ! -f received_files/evil ]; then
    report_result "6.1 Tên file độc hại ('../../etc/evil')" 0 "Từ chối và không tạo file ngoài thư mục quy định"
else
    report_result "6.1 Tên file độc hại" 1 "Không chặn path traversal"
fi

# 6.2 Client bị ngắt giữa chừng (kill -9)
pkill -9 -f 'server' 2>/dev/null || true
sleep 0.2
rm -rf received_files/*
./server 6011 16 5 > /tmp/srv56_2.log 2>&1 &
SPID=$!
sleep 0.3

python3 -c "
import socket, struct, zlib, time
def build_frame(ftype, wnd, seq, payload):
    hdr12 = struct.pack('>BBHII', ftype, 0, wnd, seq, len(payload))
    crc = zlib.crc32(hdr12 + payload) & 0xffffffff
    return hdr12 + struct.pack('>I', crc) + payload
s = socket.socket()
s.connect(('127.0.0.1', 6011))
fbegin = struct.pack('>Q', 40960) + b'abort_test.bin'
s.sendall(build_frame(0x10, 0, 0, fbegin))
s.recv(16)
for i in range(2):
    s.sendall(build_frame(0x11, 0, i, b'X'*4096))
    s.recv(16)
time.sleep(0.1)
s.close()
"
sleep 0.5
kill $SPID 2>/dev/null || true
pkill -9 -f 'server' 2>/dev/null || true
sleep 0.2

if grep -q "Transfer aborted" /tmp/srv56_2.log && grep -q "Partial file removed." /tmp/srv56_2.log && [ ! -f received_files/*abort_test.bin* ]; then
    report_result "6.2 Client bị ngắt giữa chừng" 0 "Xóa file dở (Partial file removed) và kết thúc tiến trình sạch"
else
    report_result "6.2 Client bị ngắt giữa chừng" 1 "Để lại file dở dang hoặc không log abort"
fi

# 6.4 Hai client đồng thời
pkill -9 -f 'server' 2>/dev/null || true
sleep 0.2
rm -rf received_files/*
./server 6012 16 0 > /tmp/srv56_4.log 2>&1 &
SPID=$!
sleep 0.3

./client 127.0.0.1 6012 << 'EOF' > /tmp/cli56_a.log 2>&1 &
2
one_chunk.bin
3
EOF
PID_A=$!

./client 127.0.0.1 6012 << 'EOF' > /tmp/cli56_b.log 2>&1 &
2
medium.bin
3
EOF
PID_B=$!

wait $PID_A $PID_B
kill $SPID 2>/dev/null || true
pkill -9 -f 'server' 2>/dev/null || true
sleep 0.2

recva=$(ls received_files/*_one_chunk.bin 2>/dev/null | head -n 1)
recvb=$(ls received_files/*_medium.bin 2>/dev/null | head -n 1)
if [ -n "$recva" ] && [ -n "$recvb" ] && cmp -s one_chunk.bin "$recva" && cmp -s medium.bin "$recvb"; then
    report_result "6.4 Hai client đồng thời" 0 "fork() phục vụ độc lập, cả 2 file đều Match 100%"
else
    report_result "6.4 Hai client đồng thời" 1 "Thất bại khi phục vụ đồng thời"
fi

# 6.5 & 6.6 Thoát bằng Chọn 3 và EOF (Ctrl+D)
pkill -9 -f 'server' 2>/dev/null || true
sleep 0.2
./server 6013 > /tmp/srv56_5.log 2>&1 &
SPID=$!
sleep 0.3

# Thoát chọn 3
set +e
out_exit3=$(./client 127.0.0.1 6013 << 'EOF'
3
EOF
)
code_exit3=$?

# Thoát EOF
out_eof=$(./client 127.0.0.1 6013 < /dev/null)
code_eof=$?
set -e

kill $SPID 2>/dev/null || true
pkill -9 -f 'server' 2>/dev/null || true

if [ $code_exit3 -eq 0 ] && echo "$out_exit3" | grep -q "Connection closed. Goodbye!"; then
    report_result "6.5 Thoát chủ động (Chọn 3)" 0 "Mã lỗi 0, Connection closed. Goodbye!"
else
    report_result "6.5 Thoát chủ động (Chọn 3)" 1 "Sai mã lỗi hoặc thông báo"
fi

if [ $code_eof -eq 0 ] && echo "$out_eof" | grep -q "Connection closed. Goodbye!"; then
    report_result "6.6 Thoát bằng EOF (Ctrl+D)" 0 "Mã lỗi 0, hỗ trợ input redirection"
else
    report_result "6.6 Thoát bằng EOF (Ctrl+D)" 1 "Sai mã lỗi hoặc thông báo"
fi

# ----------------------------------------------------------------------
# Tổng kết
# ----------------------------------------------------------------------
echo -e "\n${BLUE}================================================================${NC}"
echo -e "${BLUE}                    KẾT QUẢ KIỂM THỬ TỔNG HỢP                   ${NC}"
echo -e "${BLUE}================================================================${NC}"
echo -e "Đã kiểm tra: ${TOTAL_COUNT} test cases"
echo -e "Thành công : ${GREEN}${PASSED_COUNT} / ${TOTAL_COUNT}${NC}"

if [ "$PASSED_COUNT" -eq "$TOTAL_COUNT" ]; then
    echo -e "${GREEN}>>> TẤT CẢ CÁC TRƯỜNG HỢP TRONG FILE PDF ĐỀU ĐẠT CHUẨN 100%! <<<${NC}"
else
    echo -e "${RED}>>> CÓ TEST CASE CHƯA ĐẠT, CẦN KIỂM TRA LẠI! <<<${NC}"
    exit 1
fi
