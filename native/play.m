/* Movies to watch, for src/play.blood: the Mac decodes them, keeps the time and plays their sound.
 * One movie at a time, all from the main thread. */
#import <AVFoundation/AVFoundation.h>
#include <stdint.h>

static AVPlayer *player;
static AVPlayerItemVideoOutput *output;
static uint64_t film_w, film_h, film_ms;
static BOOL going;

static void turn(double seconds) { CFRunLoopRunInMode(kCFRunLoopDefaultMode, seconds, false); }

/* 1: there is a movie with a picture. */
int32_t afna_play_open(const uint8_t *path, size_t len) {
  @autoreleasepool {
    NSString *name = [[NSString alloc] initWithBytes:path length:len encoding:NSUTF8StringEncoding];
    if (!name || player) return 0;
    AVURLAsset *asset = [AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:name] options:nil];
    __block AVAssetTrack *track = nil;
    __block CMTime length = kCMTimeInvalid;
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    [asset loadValuesAsynchronouslyForKeys:@[ @"tracks", @"duration" ] completionHandler:^{
      if ([asset statusOfValueForKey:@"tracks" error:nil] == AVKeyValueStatusLoaded &&
          [asset statusOfValueForKey:@"duration" error:nil] == AVKeyValueStatusLoaded) {
        for (AVAssetTrack *t in asset.tracks) if (!track && [t.mediaType isEqualToString:AVMediaTypeVideo]) track = t;
        length = asset.duration;
      }
      dispatch_semaphore_signal(done);
    }];
    if (dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) || !track || !CMTIME_IS_NUMERIC(length)) return 0;
    /* A telephone films lying down and notes how to turn it. */
    CGRect seen = CGRectApplyAffineTransform((CGRect){CGPointZero, track.naturalSize}, track.preferredTransform);
    film_w = (uint64_t)fabs(seen.size.width), film_h = (uint64_t)fabs(seen.size.height);
    film_ms = (uint64_t)(CMTimeGetSeconds(length) * 1000);
    if (!film_w || !film_h || film_w > 8192 || film_h > 8192 || !film_ms) return 0;
    AVPlayerItem *item = [AVPlayerItem playerItemWithAsset:asset];
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations" /* Its successor needs macOS 13. */
    if (!CGAffineTransformIsIdentity(track.preferredTransform)) item.videoComposition = [AVVideoComposition videoCompositionWithPropertiesOfAsset:asset];
#pragma clang diagnostic pop
    output = [[AVPlayerItemVideoOutput alloc] initWithPixelBufferAttributes:@{
      (id)kCVPixelBufferPixelFormatTypeKey: @(kCVPixelFormatType_32BGRA) }];
    [item addOutput:output];
    player = [AVPlayer playerWithPlayerItem:item];
    player.automaticallyWaitsToMinimizeStalling = NO;
    player.actionAtItemEnd = AVPlayerActionAtItemEndPause;
  }
  return 1;
}

uint64_t afna_play_width(void) { return film_w; }
uint64_t afna_play_height(void) { return film_h; }
uint64_t afna_play_length(void) { return film_ms; }

uint64_t afna_play_at(void) {
  double s = player ? CMTimeGetSeconds(player.currentTime) : 0;
  return s > 0 ? (uint64_t)(s * 1000) : 0;
}

void afna_play_go(uint64_t on) {
  going = on != 0;
  if (going) [player play]; else [player pause];
}

void afna_play_seek(uint64_t ms) {
  [player seekToTime:CMTimeMake((int64_t)ms, 1000) toleranceBefore:kCMTimeZero toleranceAfter:kCMTimeZero];
}

void afna_play_quiet(void) { player.muted = YES; }

/* Waits a moment, then puts a new picture into `px` as RGBA. 1: there is one, 0: there is none, 2: the movie is over,
 * -1: it cannot be played. */
int32_t afna_play_picture(uint8_t *px, size_t len, uint64_t wait_ms) {
  @autoreleasepool {
    turn((double)wait_ms / 1000);
    if (!player || player.currentItem.status == AVPlayerItemStatusFailed || len < film_w * film_h * 4) return -1;
    CMTime now = player.currentTime;
    CVPixelBufferRef buf = [output hasNewPixelBufferForItemTime:now] ? [output copyPixelBufferForItemTime:now itemTimeForDisplay:NULL] : NULL;
    if (buf) {
      CVPixelBufferLockBaseAddress(buf, kCVPixelBufferLock_ReadOnly);
      const uint8_t *from = CVPixelBufferGetBaseAddress(buf);
      size_t step = CVPixelBufferGetBytesPerRow(buf), w = CVPixelBufferGetWidth(buf), h = CVPixelBufferGetHeight(buf);
      if (w > film_w) w = film_w;
      if (h > film_h) h = film_h;
      for (size_t y = 0; y < h; y++) {
        const uint32_t *in = (const uint32_t *)(from + y * step);
        uint32_t *out = (uint32_t *)(px + y * film_w * 4);
        for (size_t x = 0; x < w; x++) out[x] = (in[x] & 0xff00) | (in[x] >> 16 & 0xff) | (in[x] & 0xff) << 16 | 0xff000000u;
      }
      CVPixelBufferUnlockBaseAddress(buf, kCVPixelBufferLock_ReadOnly);
      CVPixelBufferRelease(buf);
      return 1;
    }
    return going && player.rate == 0 && afna_play_at() + 150 >= film_ms ? 2 : 0;
  }
}
