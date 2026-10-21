/* net.c - lop nhap/xuat tren TCP stream. SINH VIEN CAI DAT cac ham duoi day.
 * Xem mo ta khung tin trong de bai (muc 3) va khai bao trong proto.h. */
#define _GNU_SOURCE
#include "proto.h"
#include <errno.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

/* Gui du n byte. Xu ly gui thieu (send tra ve < n) va EINTR.
 * Dung MSG_NOSIGNAL de khong bi SIGPIPE.
 * Tra ve n neu thanh cong, -1 neu loi. */
ssize_t send_all(int fd, const void *buf, size_t n)
{
    const uint8_t *p = (const uint8_t *)buf;
    size_t total = 0;
    while (total < n) {
        ssize_t r = send(fd, p + total, n - total, MSG_NOSIGNAL);
        if (r < 0) {
            if (errno == EINTR)
                continue;
            return -1;
        }
        if (r == 0) {
            return -1;
        }
        total += (size_t)r;
    }
    return (ssize_t)total;
}

/* Nhan du n byte. Xu ly nhan thieu va EINTR.
 * Tra ve: n neu du; 0 neu doi phuong dong ket noi truoc khi gui byte nao;
 *         -1 neu loi hoac doi phuong dong giua chung. */
ssize_t recv_all(int fd, void *buf, size_t n)
{
    uint8_t *p = (uint8_t *)buf;
    size_t total = 0;
    while (total < n) {
        ssize_t r = recv(fd, p + total, n - total, 0);
        if (r < 0) {
            if (errno == EINTR)
                continue;
            return -1;
        }
        if (r == 0) {
            if (total == 0) {
                return 0;
            }
            return -1;
        }
        total += (size_t)r;
    }
    return (ssize_t)total;
}

/* Dung khung vao out: header 16 byte (big-endian) + payload.
 * CRC32 tinh tren 12 byte dau cua header noi voi payload (xem de bai),
 * ghi vao byte 12..15. Tra ve tong so byte cua khung.
 * Luu y: payload co the trung vung nho voi out + HDR_LEN (dung memmove). */
size_t build_frame(uint8_t *out, uint8_t type, uint16_t wnd, uint32_t seq,
                   const void *payload, uint32_t len)
{
    out[0] = type;
    out[1] = 0; /* flags */
    put16(out + 2, wnd);
    put32(out + 4, seq);
    put32(out + 8, len);

    if (payload != NULL && len > 0 && out + HDR_LEN != payload) {
        memmove(out + HDR_LEN, payload, len);
    }

    uint32_t c = crc32_calc(out, 12, 0);
    if (len > 0) {
        c = crc32_calc(out + HDR_LEN, len, c);
    }
    put32(out + 12, c);

    return HDR_LEN + len;
}

/* Dung khung roi gui bang send_all. Tra ve 0 neu thanh cong, -1 neu loi. */
int send_frame(int fd, uint8_t type, uint16_t wnd, uint32_t seq,
               const void *payload, uint32_t len)
{
    if (len > MAX_PAYLOAD)
        return -1;

    uint8_t frame[HDR_LEN + MAX_PAYLOAD];
    size_t total = build_frame(frame, type, wnd, seq, payload, len);
    ssize_t sent = send_all(fd, frame, total);
    if (sent == (ssize_t)total) {
        return 0;
    }
    return -1;
}

/* Nhan tron mot khung: doc 16 byte header, doc len byte payload (vao payload,
 * bo dem toi thieu MAX_PAYLOAD + 1 byte), kiem tra CRC32.
 * Ma tra ve: RF_OK, RF_EOF, RF_ERR, RF_CRC, RF_PROTO (xem proto.h).
 * Voi RF_CRC phai da doc het payload de luong byte khong bi lech khung. */
int recv_frame(int fd, frame_hdr_t *h, uint8_t *payload)
{
    uint8_t hdr[HDR_LEN];
    ssize_t r = recv_all(fd, hdr, HDR_LEN);
    if (r == 0)
        return RF_EOF;
    if (r < 0)
        return RF_ERR;

    h->type  = hdr[0];
    h->flags = hdr[1];
    h->wnd   = get16(hdr + 2);
    h->seq   = get32(hdr + 4);
    h->len   = get32(hdr + 8);
    uint32_t expected_crc = get32(hdr + 12);

    if (h->len > MAX_PAYLOAD) {
        return RF_PROTO;
    }

    if (h->len > 0) {
        ssize_t pr = recv_all(fd, payload, h->len);
        if (pr != (ssize_t)h->len)
            return RF_ERR;
    }
    payload[h->len] = '\0';

    uint32_t c = crc32_calc(hdr, 12, 0);
    if (h->len > 0)
        c = crc32_calc(payload, h->len, c);

    if (c != expected_crc)
        return RF_CRC;

    return RF_OK;
}
