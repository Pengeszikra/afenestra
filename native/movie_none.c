/* Movies need macOS so far; GIFs work everywhere. */
#include <stddef.h>
#include <stdint.h>

int32_t afna_movie_open(const uint8_t *path, size_t len, uint64_t w, uint64_t h) { (void)path, (void)len, (void)w, (void)h; return 0; }
int32_t afna_movie_frame(const uint8_t *px, size_t len, uint64_t stride, uint64_t from, uint64_t w, uint64_t h, uint64_t ms) {
  (void)px, (void)len, (void)stride, (void)from, (void)w, (void)h, (void)ms;
  return -1;
}
int32_t afna_movie_close(uint64_t ms) { (void)ms; return 0; }

int32_t afna_play_open(const uint8_t *path, size_t len) { (void)path, (void)len; return 0; }
uint64_t afna_play_width(void) { return 0; }
uint64_t afna_play_height(void) { return 0; }
uint64_t afna_play_length(void) { return 0; }
uint64_t afna_play_at(void) { return 0; }
void afna_play_go(uint64_t on) { (void)on; }
void afna_play_seek(uint64_t ms) { (void)ms; }
int32_t afna_play_picture(uint8_t *px, size_t len, uint64_t wait_ms) { (void)px, (void)len, (void)wait_ms; return -1; }
void afna_play_quiet(void) {}

int32_t afna_still_open(const uint8_t *path, size_t len, uint64_t most) { (void)path, (void)len, (void)most; return 0; }
uint64_t afna_still_width(void) { return 0; }
uint64_t afna_still_height(void) { return 0; }
int32_t afna_still_take(uint8_t *px, size_t len) { (void)px, (void)len; return 0; }
