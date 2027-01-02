/* Movies need macOS so far; GIFs work everywhere. */
#include <stddef.h>
#include <stdint.h>

int32_t afna_movie_open(const uint8_t *path, size_t len, uint64_t w, uint64_t h) { (void)path, (void)len, (void)w, (void)h; return 0; }
int32_t afna_movie_frame(const uint8_t *px, size_t len, uint64_t stride, uint64_t from, uint64_t w, uint64_t h, uint64_t ms) {
  (void)px, (void)len, (void)stride, (void)from, (void)w, (void)h, (void)ms;
  return -1;
}
int32_t afna_movie_close(uint64_t ms) { (void)ms; return 0; }
