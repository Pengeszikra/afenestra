/* Loaded into a program that `afna run` starts (DYLD_INSERT_LIBRARIES). It stands between the
 * program and SDL2: the window stays hidden, every finished OpenGL frame goes to Afenestra, and what the
 * hand does in the pane comes back as SDL events.
 *
 * They meet in the folder AFNA_GUEST_DIR:
 *   events   lines from Afenestra: "S w h" for the pane's size, and the events of src/ray.blood
 *   frame-N  pixels, RGBA, top row first; three files in turn, so Afenestra reads one while the next is filled
 *   now      "count N pixels-wide pixels-high points-wide points-high", the newest frame
 */
#include <SDL.h>
#include <OpenGL/gl3.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define SLOTS 3
#define FRAME_MS 1000.0 / 60
/* This close to the edge of the pane, a program that holds the mouse keeps turning. */
#define EDGE 0.06f

static char dir[900];
static int on, events_fd = -1, now_fd = -1, owner;
static off_t heard;
static char line[8192];
static size_t line_len;
static SDL_Window *win;
static int pane_w, pane_h, resizable;

static Uint8 keys[SDL_NUM_SCANCODES];
static Uint32 buttons;
static int mouse_x, mouse_y, rel_x, rel_y, inside, held, typing = 1, down_sent;
static float wheel_x, wheel_y;
static SDL_Keymod mods;

__attribute__((constructor)) static void begin(void) {
  const char *d = getenv("AFNA_GUEST_DIR"), *o = getenv("AFNA_RAY_OWNER");
  if (!d || strlen(d) >= sizeof dir) return;
  strcpy(dir, d);
  owner = o ? atoi(o) : 0;
}

static int file(const char *name, int flags) {
  char path[1000];
  snprintf(path, sizeof path, "%s/%s", dir, name);
  return open(path, flags | O_CLOEXEC, 0600);
}

/* ---- from Afenestra ---- */

static SDL_Keymod mods_of(int m) {
  return (SDL_Keymod)((m & 1 ? KMOD_LSHIFT : 0) | (m & 2 ? KMOD_LCTRL : 0) | (m & 4 ? KMOD_LALT : 0) | (m & 8 ? KMOD_LGUI : 0));
}

/* A queue of our own: the SDL2 that is built on SDL3 crashes when a text event is pushed into its queue. */
#define QUEUE 1024
static SDL_Event queue[QUEUE];
static unsigned first, waiting;

static void push(SDL_Event *e) {
  if (waiting == QUEUE) return;
  e->common.timestamp = SDL_GetTicks();
  queue[(first + waiting++) % QUEUE] = *e;
}

static int pull(SDL_Event *e) {
  if (!waiting) return 0;
  if (!e) return 1;
  *e = queue[first];
  first = (first + 1) % QUEUE, waiting--;
  return 1;
}

static void moved(int x, int y, int dx, int dy) {
  SDL_Event e = {0};
  rel_x += dx, rel_y += dy;
  e.type = SDL_MOUSEMOTION;
  e.motion.windowID = SDL_GetWindowID(win);
  e.motion.state = buttons;
  e.motion.x = x, e.motion.y = y, e.motion.xrel = dx, e.motion.yrel = dy;
  push(&e);
}

static void window_event(int kind) {
  SDL_Event e = {0};
  e.type = SDL_WINDOWEVENT;
  e.window.windowID = SDL_GetWindowID(win);
  e.window.event = (Uint8)kind;
  push(&e);
}

static void focus(int yes) {
  if (yes == down_sent) return;
  down_sent = yes;
  window_event(yes ? SDL_WINDOWEVENT_FOCUS_GAINED : SDL_WINDOWEVENT_FOCUS_LOST);
}

static void obey(char *s) {
  int n[16], count = 0;
  if (sscanf(s, "S %d %d", &n[0], &n[1]) == 2) {
    if (n[0] < 1 || n[1] < 1) return;
    pane_w = n[0], pane_h = n[1];
    if (win && resizable) SDL_SetWindowSize(win, pane_w, pane_h);
    return;
  }
  if (*s++ != '[' || !win) return;
  double f[16] = {0};
  char text[SDL_TEXTINPUTEVENT_TEXT_SIZE] = {0};
  for (char *end; count < 16; s = end + 1) {
    f[count] = strtod(s, &end);
    if (end == s) return;
    n[count] = (int)f[count];
    count++;
    if (*end != ',') break;
  }
  for (int i = count; i < 16; i++) n[i] = 0;
  SDL_Event e = {0};
  Uint32 id = SDL_GetWindowID(win);
  switch (n[0]) {
  case 1: {
    int dx = inside ? n[1] - mouse_x : 0, dy = inside ? n[2] - mouse_y : 0;
    if (!inside) window_event(SDL_WINDOWEVENT_ENTER);
    inside = 1;
    mouse_x = n[1], mouse_y = n[2], mods = mods_of(n[3]);
    if (dx || dy || !held) moved(mouse_x, mouse_y, dx, dy);
    break;
  }
  case 2: case 3:
    focus(1);
    inside = 1, mouse_x = n[1], mouse_y = n[2], mods = mods_of(n[3]);
    if (n[4] < 1 || n[4] > 5) return;
    buttons = n[0] == 2 ? buttons | SDL_BUTTON(n[4]) : buttons & ~SDL_BUTTON(n[4]);
    e.type = n[0] == 2 ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
    e.button.windowID = id, e.button.button = (Uint8)n[4], e.button.state = n[0] == 2, e.button.clicks = (Uint8)n[5];
    e.button.x = mouse_x, e.button.y = mouse_y;
    push(&e);
    break;
  case 4:
    wheel_x += (float)f[1], wheel_y += (float)f[2];
    e.type = SDL_MOUSEWHEEL;
    e.wheel.windowID = id;
    /* Whole notches for programs that know only those. */
    e.wheel.x = (int)wheel_x, e.wheel.y = (int)wheel_y;
    wheel_x -= (float)e.wheel.x, wheel_y -= (float)e.wheel.y;
    e.wheel.preciseX = (float)f[1], e.wheel.preciseY = (float)f[2];
    e.wheel.mouseX = mouse_x, e.wheel.mouseY = mouse_y;
    push(&e);
    break;
  case 5: case 6:
    focus(1);
    if (n[2] < 1 || n[2] >= SDL_NUM_SCANCODES) return;
    mods = mods_of(n[3]);
    keys[n[2]] = n[0] == 5;
    e.type = n[0] == 5 ? SDL_KEYDOWN : SDL_KEYUP;
    e.key.windowID = id, e.key.state = n[0] == 5, e.key.repeat = (Uint8)n[4];
    e.key.keysym.scancode = (SDL_Scancode)n[2], e.key.keysym.mod = (Uint16)mods;
    /* Afenestra names letters and signs; the other keys are known by their place. */
    e.key.keysym.sym = n[1] ? n[1] : SDL_GetKeyFromScancode((SDL_Scancode)n[2]);
    push(&e);
    break;
  case 7:
    if (!typing) return;
    for (int i = 1; i < count; i++) text[i - 1] = (char)n[i];
    e.type = SDL_TEXTINPUT, e.text.windowID = id;
    memcpy(e.text.text, text, sizeof text);
    push(&e);
    break;
  case 8: focus(0); /* fallthrough */
  case 12:
    if (inside) window_event(SDL_WINDOWEVENT_LEAVE);
    inside = 0;
    break;
  case 11:
    e.type = SDL_QUIT;
    push(&e);
    break;
  }
}

static void feed(void) {
  if (!on) return;
  char got[4096];
  for (ssize_t n; (n = pread(events_fd, got, sizeof got, heard)) > 0;) {
    heard += n;
    for (ssize_t i = 0; i < n; i++) {
      if (got[i] != '\n') { if (line_len < sizeof line - 1) line[line_len++] = got[i]; continue; }
      line[line_len] = 0, line_len = 0;
      obey(line);
    }
  }
}

/* Afenestra cannot hold the pointer in the pane, so at its edge the look goes on by itself. */
static void lean(void) {
  if (!held || !inside || buttons || !win) return;
  int w, h, dx = 0, dy = 0;
  SDL_GetWindowSize(win, &w, &h);
  float x = (float)mouse_x / (float)w, y = (float)mouse_y / (float)h;
  if (x < EDGE) dx = -(int)(12 * (1 - x / EDGE)); else if (x > 1 - EDGE) dx = (int)(12 * (1 - (1 - x) / EDGE));
  if (y < EDGE) dy = -(int)(8 * (1 - y / EDGE)); else if (y > 1 - EDGE) dy = (int)(8 * (1 - (1 - y) / EDGE));
  if (dx || dy) moved(mouse_x, mouse_y, dx, dy);
}

/* ---- to Afenestra ---- */

static struct { int fd; unsigned char *px; size_t len; } slot[SLOTS];
static struct { GLuint pbo; size_t len; int w, h, pw, ph, asked; GLsync done; } shot[SLOTS];
static unsigned long count;
static GLuint flat_fb, flat_rb;
static int flat_w, flat_h;

static int room(int i, size_t need) {
  if (slot[i].len >= need) return 1;
  char name[16];
  snprintf(name, sizeof name, "frame-%d", i);
  if (!slot[i].px && (slot[i].fd = file(name, O_RDWR | O_CREAT)) < 0) return 0;
  /* It only grows: Afenestra may be reading the old part. */
  if (ftruncate(slot[i].fd, (off_t)need)) return 0;
  if (slot[i].px) munmap(slot[i].px, slot[i].len);
  slot[i].px = mmap(0, need, PROT_READ | PROT_WRITE, MAP_SHARED, slot[i].fd, 0);
  if (slot[i].px == MAP_FAILED) { slot[i].px = 0, slot[i].len = 0; close(slot[i].fd); return 0; }
  slot[i].len = need;
  return 1;
}

static void publish(const unsigned char *px, int pw, int ph, int w, int h) {
  int i = (int)(count % SLOTS);
  size_t row = (size_t)pw * 4;
  if (!room(i, row * (size_t)ph)) return;
  for (int y = 0; y < ph; y++) {
    const Uint32 *from = (const Uint32 *)(px + row * (size_t)(ph - 1 - y));
    Uint32 *to = (Uint32 *)(slot[i].px + row * (size_t)y);
    for (int x = 0; x < pw; x++) to[x] = from[x] | 0xff000000u;
  }
  char now[96];
  int n = snprintf(now, sizeof now, "%lu %d %d %d %d %d", ++count, i, pw, ph, w, h);
  /* One write of one length: a reader sees the old line or the new one. */
  memset(now + n, ' ', sizeof now - (size_t)n);
  pwrite(now_fd, now, sizeof now, 0);
}

/* The card needs a moment for a frame. Asking for it and fetching it one or two frames later keeps the
 * program from waiting. */
static void take(void) {
  static int next, fences = -1;
  if (fences < 0) {
    /* An OpenGL 2.1 program has none: there, fetching a frame waits for it. */
    int major = 0, minor = 0;
    const char *v = (const char *)glGetString(GL_VERSION);
    if (v) sscanf(v, "%d.%d", &major, &minor);
    fences = major * 10 + minor >= 32;
  }
  int pw, ph, w, h;
  SDL_GL_GetDrawableSize(win, &pw, &ph);
  SDL_GetWindowSize(win, &w, &h);
  if (pw < 1 || ph < 1) return;
  GLint read, draw, pack, align, row, skip_r, skip_p, samples, from, rb;
  glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read);
  glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &draw);
  glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &pack);
  glGetIntegerv(GL_PACK_ALIGNMENT, &align);
  glGetIntegerv(GL_PACK_ROW_LENGTH, &row);
  glGetIntegerv(GL_PACK_SKIP_ROWS, &skip_r);
  glGetIntegerv(GL_PACK_SKIP_PIXELS, &skip_p);
  glPixelStorei(GL_PACK_ALIGNMENT, 4);
  glPixelStorei(GL_PACK_ROW_LENGTH, 0);
  glPixelStorei(GL_PACK_SKIP_ROWS, 0);
  glPixelStorei(GL_PACK_SKIP_PIXELS, 0);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glGetIntegerv(GL_READ_BUFFER, &from);
  glReadBuffer(GL_BACK);

  /* What is ready goes out, oldest first. */
  for (int k = 0; k < SLOTS; k++) {
    int i = (next + k) % SLOTS;
    if (!shot[i].asked) continue;
    /* The buffer that is needed now has to be waited for. */
    if (fences) {
      GLenum s = glClientWaitSync(shot[i].done, GL_SYNC_FLUSH_COMMANDS_BIT, k ? 0 : 200000000);
      if (s != GL_ALREADY_SIGNALED && s != GL_CONDITION_SATISFIED) break;
      glDeleteSync(shot[i].done);
    } else if (k) break;
    shot[i].asked = 0;
    glBindBuffer(GL_PIXEL_PACK_BUFFER, shot[i].pbo);
    const void *px = glMapBuffer(GL_PIXEL_PACK_BUFFER, GL_READ_ONLY);
    if (px) publish(px, shot[i].pw, shot[i].ph, shot[i].w, shot[i].h);
    glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
  }

  glGetIntegerv(GL_SAMPLE_BUFFERS, &samples);
  if (samples) {
    /* A smoothed window has to be flattened before it can be read. */
    glGetIntegerv(GL_RENDERBUFFER_BINDING, &rb);
    if (!flat_fb) glGenFramebuffers(1, &flat_fb), glGenRenderbuffers(1, &flat_rb);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, flat_fb);
    if (flat_w != pw || flat_h != ph) {
      glBindRenderbuffer(GL_RENDERBUFFER, flat_rb);
      glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, pw, ph);
      glFramebufferRenderbuffer(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, flat_rb);
      flat_w = pw, flat_h = ph;
    }
    glBindRenderbuffer(GL_RENDERBUFFER, (GLuint)rb);
    GLboolean cut = glIsEnabled(GL_SCISSOR_TEST);
    glDisable(GL_SCISSOR_TEST);
    glBlitFramebuffer(0, 0, pw, ph, 0, 0, pw, ph, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    if (cut) glEnable(GL_SCISSOR_TEST);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, flat_fb);
  }

  int i = next;
  size_t need = (size_t)pw * (size_t)ph * 4;
  if (!shot[i].asked) {
    if (!shot[i].pbo) glGenBuffers(1, &shot[i].pbo);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, shot[i].pbo);
    if (shot[i].len != need) glBufferData(GL_PIXEL_PACK_BUFFER, (GLsizeiptr)need, 0, GL_STREAM_READ), shot[i].len = need;
    glReadPixels(0, 0, pw, ph, GL_RGBA, GL_UNSIGNED_BYTE, 0);
    shot[i].w = w, shot[i].h = h, shot[i].pw = pw, shot[i].ph = ph;
    if (fences) shot[i].done = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    shot[i].asked = 1;
    next = (next + 1) % SLOTS;
  }

  glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
  glReadBuffer((GLenum)from);
  glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)read);
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)draw);
  glBindBuffer(GL_PIXEL_PACK_BUFFER, (GLuint)pack);
  glPixelStorei(GL_PACK_ALIGNMENT, align);
  glPixelStorei(GL_PACK_ROW_LENGTH, row);
  glPixelStorei(GL_PACK_SKIP_ROWS, skip_r);
  glPixelStorei(GL_PACK_SKIP_PIXELS, skip_p);
}

/* ---- in SDL's place ---- */

#define PUT(name) \
  __attribute__((used, section("__DATA,__interpose"))) static struct { const void *ours, *theirs; } put_##name = {(const void *)my_##name, (const void *)name}

static SDL_Window *my_SDL_CreateWindow(const char *title, int x, int y, int w, int h, Uint32 flags) {
  /* Only the first window that OpenGL draws in goes to the pane. */
  if (win || !dir[0] || !(flags & SDL_WINDOW_OPENGL)) return SDL_CreateWindow(title, x, y, w, h, flags);
  events_fd = file("events", O_RDONLY);
  now_fd = file("now", O_RDWR | O_CREAT);
  if (events_fd < 0 || now_fd < 0) return SDL_CreateWindow(title, x, y, w, h, flags);
  on = 1;
  /* This is the program that was meant, not one that starts it. What it starts is on its own. */
  unsetenv("DYLD_INSERT_LIBRARIES");
  unsetenv("AFNA_GUEST_DIR");
  /* Afenestra says how large the pane is as soon as it has seen the program. */
  for (int i = 0; i < 100 && !pane_w; i++) { feed(); if (!pane_w) usleep(10000); }
  resizable = (flags & (SDL_WINDOW_RESIZABLE | SDL_WINDOW_FULLSCREEN | SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_MAXIMIZED)) != 0;
  if (resizable && pane_w) w = pane_w, h = pane_h;
  flags &= ~(Uint32)(SDL_WINDOW_SHOWN | SDL_WINDOW_FULLSCREEN | SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_MAXIMIZED | SDL_WINDOW_INPUT_GRABBED);
  if (getenv("AFNA_GUEST_LIGHT")) flags &= ~(Uint32)SDL_WINDOW_ALLOW_HIGHDPI;
  win = SDL_CreateWindow(title, x, y, w, h, flags | SDL_WINDOW_HIDDEN);
  if (!win) on = 0;
  return win;
}

static void my_SDL_GL_SwapWindow(SDL_Window *w) {
  if (!on || w != win) { SDL_GL_SwapWindow(w); return; }
  static Uint64 last;
  static unsigned beat;
  take();
  SDL_GL_SwapWindow(w);
  /* A hidden window has no screen to wait for. */
  double ms = 1e3 * (double)(SDL_GetPerformanceCounter() - last) / (double)SDL_GetPerformanceFrequency();
  if (last && ms < FRAME_MS) usleep((useconds_t)(1e3 * (FRAME_MS - ms)));
  last = SDL_GetPerformanceCounter();
  lean();
  /* Without Afenestra nobody could see or close the program. */
  if (++beat % 60 == 0 && owner > 0 && kill(owner, 0)) exit(0);
}

static int my_SDL_PollEvent(SDL_Event *e) { feed(); return pull(e) || SDL_PollEvent(e); }
static void my_SDL_PumpEvents(void) { feed(); SDL_PumpEvents(); }
static int my_SDL_WaitEventTimeout(SDL_Event *e, int ms) {
  if (!on) return SDL_WaitEventTimeout(e, ms);
  Uint64 until = SDL_GetTicks64() + (Uint64)(ms < 0 ? 0 : ms);
  for (;;) {
    feed();
    if (pull(e) || SDL_PollEvent(e)) return 1;
    if (ms >= 0 && SDL_GetTicks64() >= until) return 0;
    if (owner > 0 && kill(owner, 0)) exit(0);
    SDL_Delay(4);
  }
}
static int my_SDL_PeepEvents(SDL_Event *e, int n, SDL_eventaction what, Uint32 low, Uint32 high) {
  if (!on || what == SDL_ADDEVENT) return SDL_PeepEvents(e, n, what, low, high);
  int got = 0;
  unsigned kept = 0, all = waiting;
  for (unsigned i = 0; i < all; i++) {
    SDL_Event x = queue[(first + i) % QUEUE];
    int fits = x.type >= low && x.type <= high && (!e || got < n);
    if (fits) { if (e) e[got] = x; got++; }
    if (!fits || what == SDL_PEEKEVENT || !e) queue[(first + kept++) % QUEUE] = x;
  }
  waiting = kept;
  if (e && got >= n) return got;
  int more = SDL_PeepEvents(e ? e + got : 0, n - got, what, low, high);
  return more < 0 ? (got ? got : more) : got + more;
}
static int my_SDL_WaitEvent(SDL_Event *e) { return on ? my_SDL_WaitEventTimeout(e, -1) : SDL_WaitEvent(e); }

static const Uint8 *my_SDL_GetKeyboardState(int *n) {
  if (!on) return SDL_GetKeyboardState(n);
  if (n) *n = SDL_NUM_SCANCODES;
  return keys;
}
static SDL_Keymod my_SDL_GetModState(void) { return on ? mods : SDL_GetModState(); }
static Uint32 my_SDL_GetMouseState(int *x, int *y) {
  if (!on) return SDL_GetMouseState(x, y);
  if (x) *x = mouse_x;
  if (y) *y = mouse_y;
  return buttons;
}
static Uint32 my_SDL_GetRelativeMouseState(int *x, int *y) {
  if (!on) return SDL_GetRelativeMouseState(x, y);
  if (x) *x = rel_x;
  if (y) *y = rel_y;
  rel_x = rel_y = 0;
  return buttons;
}
/* The pointer belongs to Afenestra and the rest of the screen: the program only thinks it holds it. */
static int my_SDL_SetRelativeMouseMode(SDL_bool yes) {
  if (!on) return SDL_SetRelativeMouseMode(yes);
  held = yes == SDL_TRUE;
  return 0;
}
static SDL_bool my_SDL_GetRelativeMouseMode(void) { return on ? (held ? SDL_TRUE : SDL_FALSE) : SDL_GetRelativeMouseMode(); }
static void my_SDL_WarpMouseInWindow(SDL_Window *w, int x, int y) { if (!on) SDL_WarpMouseInWindow(w, x, y); }
static int my_SDL_CaptureMouse(SDL_bool yes) { return on ? 0 : SDL_CaptureMouse(yes); }
static void my_SDL_SetWindowGrab(SDL_Window *w, SDL_bool yes) { if (!on || w != win) SDL_SetWindowGrab(w, yes); }
static int my_SDL_ShowCursor(int yes) { return on ? 1 : SDL_ShowCursor(yes); }

static void my_SDL_StartTextInput(void) { typing = 1; if (!on) SDL_StartTextInput(); }
static void my_SDL_StopTextInput(void) { typing = 0; if (!on) SDL_StopTextInput(); }
static SDL_bool my_SDL_IsTextInputActive(void) { return on ? (typing ? SDL_TRUE : SDL_FALSE) : SDL_IsTextInputActive(); }

/* The pane decides where the window is and how large. */
static void my_SDL_ShowWindow(SDL_Window *w) { if (!on || w != win) SDL_ShowWindow(w); }
static void my_SDL_RaiseWindow(SDL_Window *w) { if (!on || w != win) SDL_RaiseWindow(w); }
static void my_SDL_MaximizeWindow(SDL_Window *w) { if (!on || w != win) SDL_MaximizeWindow(w); }
static int my_SDL_SetWindowFullscreen(SDL_Window *w, Uint32 f) { return on && w == win ? 0 : SDL_SetWindowFullscreen(w, f); }
static void my_SDL_SetWindowSize(SDL_Window *w, int x, int y) { if (!on || w != win || !resizable) SDL_SetWindowSize(w, x, y); }
static Uint32 my_SDL_GetWindowFlags(SDL_Window *w) {
  Uint32 f = SDL_GetWindowFlags(w);
  return on && w == win ? (f & ~(Uint32)SDL_WINDOW_HIDDEN) | SDL_WINDOW_SHOWN | SDL_WINDOW_INPUT_FOCUS | SDL_WINDOW_MOUSE_FOCUS : f;
}

PUT(SDL_CreateWindow); PUT(SDL_GL_SwapWindow); PUT(SDL_PollEvent); PUT(SDL_PumpEvents); PUT(SDL_PeepEvents); PUT(SDL_WaitEvent);
PUT(SDL_WaitEventTimeout); PUT(SDL_GetKeyboardState); PUT(SDL_GetModState); PUT(SDL_GetMouseState);
PUT(SDL_GetRelativeMouseState); PUT(SDL_SetRelativeMouseMode); PUT(SDL_GetRelativeMouseMode); PUT(SDL_WarpMouseInWindow);
PUT(SDL_CaptureMouse); PUT(SDL_SetWindowGrab); PUT(SDL_ShowCursor); PUT(SDL_StartTextInput); PUT(SDL_StopTextInput);
PUT(SDL_IsTextInputActive); PUT(SDL_ShowWindow); PUT(SDL_RaiseWindow); PUT(SDL_MaximizeWindow);
PUT(SDL_SetWindowFullscreen); PUT(SDL_SetWindowSize); PUT(SDL_GetWindowFlags);
