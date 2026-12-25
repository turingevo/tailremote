#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

int tr_clipboard_x11_read(char *mime_out, size_t mime_cap,
                          uint8_t **data_out, size_t *len_out);
int tr_clipboard_x11_write(const char *mime, const uint8_t *data, size_t len);

#ifdef __cplusplus
}
#endif
