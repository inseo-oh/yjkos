#include <kernel/io/co.h>
#include <kernel/io/stream.h>
#include <kernel/lib/diagnostics.h>
#include <kernel/lib/strutil.h>
#include <limits.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/types.h>

/* XXX: We have to bring rest of kernel stream API to libc as normal stdio API. */

struct vsnprintf_stream {
    struct stream stream;
    char *restrict dest;
    size_t remaininglen;
};

[[nodiscard]] static ssize_t vsnprintf_stream_op_write(struct stream *self, void *buf, size_t size) {
    assert(size < STREAM_MAX_TRANSFER_SIZE);
    struct vsnprintf_stream *stream = self->data;
    size_t write_len = size;
    if (stream->remaininglen < write_len) {
        write_len = stream->remaininglen;
    }
    vmemcpy(stream->dest, buf, write_len);
    stream->dest[write_len] = '\0';
    stream->remaininglen -= write_len;
    stream->dest += write_len;
    return (ssize_t)write_len;
}

static const struct stream_ops VSNPRINTF_STREAM_OPS = {
    .write = vsnprintf_stream_op_write,
};

int vsnprintf(char *restrict str, size_t size, char const *fmt, va_list ap) {
    assert(size <= INT_MAX);
    struct vsnprintf_stream stream;
    stream.dest = str;
    stream.remaininglen = size - 1;
    stream.stream.ops = &VSNPRINTF_STREAM_OPS;
    stream.stream.data = &stream;
    return stream_vprintf(&stream.stream, fmt, ap);
}

int vsprintf(char *restrict str, char const *fmt, va_list ap) {
    return vsnprintf(str, SIZE_MAX, fmt, ap);
}

int snprintf(char *restrict str, size_t size, char const *fmt, ...) {
    assert(size <= INT_MAX);
    va_list ap;
    va_start(ap, fmt);
    int ret = vsnprintf(str, size, fmt, ap);
    va_end(ap);
    return ret;
}

int sprintf(char *restrict str, char const *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int ret = vsprintf(str, fmt, ap);
    va_end(ap);
    return ret;
}
