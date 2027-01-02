/* Movies of the window, for src/reel.blood: pictures go in, H.264 in an .mp4 comes out, made by the Mac's own encoder.
 * One movie at a time, all from the main thread. */
#import <AVFoundation/AVFoundation.h>
#include <stdint.h>
#include <string.h>

static AVAssetWriter *writer;
static AVAssetWriterInput *input;
static AVAssetWriterInputPixelBufferAdaptor *adaptor;
static size_t movie_w, movie_h;
static CMTime last;

static void drop(void) { writer = nil; input = nil; adaptor = nil; }

/* `w` and `h` are even. */
int32_t afna_movie_open(const uint8_t *path, size_t len, uint64_t w, uint64_t h) {
  if (writer || w < 2 || h < 2 || w > 8192 || h > 8192) return 0;
  @autoreleasepool {
    NSString *name = [[NSString alloc] initWithBytes:path length:len encoding:NSUTF8StringEncoding];
    if (!name) return 0;
    writer = [AVAssetWriter assetWriterWithURL:[NSURL fileURLWithPath:name] fileType:AVFileTypeMPEG4 error:nil];
    if (!writer) return 0;
    /* What is written so far can be played even if this program is killed. */
    writer.movieFragmentInterval = CMTimeMake(5, 1);
    BOOL big = w > 4096 || h > 2304;
    input = [AVAssetWriterInput assetWriterInputWithMediaType:AVMediaTypeVideo outputSettings:@{
      AVVideoCodecKey: big ? AVVideoCodecTypeHEVC : AVVideoCodecTypeH264,
      AVVideoWidthKey: @(w), AVVideoHeightKey: @(h),
      AVVideoColorPropertiesKey: @{
        AVVideoColorPrimariesKey: AVVideoColorPrimaries_ITU_R_709_2,
        AVVideoTransferFunctionKey: AVVideoTransferFunction_ITU_R_709_2,
        AVVideoYCbCrMatrixKey: AVVideoYCbCrMatrix_ITU_R_709_2 },
      AVVideoCompressionPropertiesKey: @{ AVVideoAverageBitRateKey: @(w * h * 4), AVVideoExpectedSourceFrameRateKey: @30 } }];
    input.expectsMediaDataInRealTime = YES;
    adaptor = [AVAssetWriterInputPixelBufferAdaptor assetWriterInputPixelBufferAdaptorWithAssetWriterInput:input
      sourcePixelBufferAttributes:@{
        (id)kCVPixelBufferPixelFormatTypeKey: @(kCVPixelFormatType_32BGRA),
        (id)kCVPixelBufferWidthKey: @(w), (id)kCVPixelBufferHeightKey: @(h),
        (id)kCVPixelBufferIOSurfacePropertiesKey: @{} }];
    if (![writer canAddInput:input]) { drop(); return 0; }
    [writer addInput:input];
    if (![writer startWriting]) { drop(); return 0; }
    [writer startSessionAtSourceTime:kCMTimeZero];
    movie_w = w; movie_h = h; last = CMTimeMake(-1, 1000);
  }
  return 1;
}

/* Adds the part of a BGRA picture that starts at `from` and is `w` by `h`. What the movie has more is black, what it has
 * less is cut. 1: added, 0: the encoder is busy, so this one is left out, -1: the movie has failed. */
int32_t afna_movie_frame(const uint8_t *px, size_t len, uint64_t stride, uint64_t from, uint64_t w, uint64_t h, uint64_t ms) {
  if (!writer || writer.status != AVAssetWriterStatusWriting) return -1;
  CMTime at = CMTimeMake((int64_t)ms, 1000);
  if (!input.readyForMoreMediaData || CMTimeCompare(at, last) <= 0) return 0;
  size_t cols = w < movie_w ? w : movie_w, rows = h < movie_h ? h : movie_h;
  if (rows && (stride > len || from + stride * (rows - 1) + cols * 4 > len)) return -1;
  @autoreleasepool {
    CVPixelBufferRef buf = NULL;
    if (!adaptor.pixelBufferPool || CVPixelBufferPoolCreatePixelBuffer(NULL, adaptor.pixelBufferPool, &buf)) return 0;
    CVPixelBufferLockBaseAddress(buf, 0);
    uint8_t *to = CVPixelBufferGetBaseAddress(buf);
    size_t step = CVPixelBufferGetBytesPerRow(buf);
    for (size_t y = 0; y < movie_h; y++, to += step) {
      size_t n = y < rows ? cols * 4 : 0;
      if (n) memcpy(to, px + from + y * stride, n);
      memset(to + n, 0, movie_w * 4 - n);
    }
    CVPixelBufferUnlockBaseAddress(buf, 0);
    BOOL ok = [adaptor appendPixelBuffer:buf withPresentationTime:at];
    CVPixelBufferRelease(buf);
    if (!ok) return -1;
    last = at;
  }
  return 1;
}

/* The last picture stays until `ms`. */
int32_t afna_movie_close(uint64_t ms) {
  if (!writer) return 0;
  BOOL ok = NO;
  @autoreleasepool {
    if (writer.status == AVAssetWriterStatusWriting) {
      CMTime end = CMTimeMake((int64_t)ms, 1000);
      [input markAsFinished];
      if (CMTimeCompare(end, last) > 0) [writer endSessionAtSourceTime:end];
      dispatch_semaphore_t done = dispatch_semaphore_create(0);
      [writer finishWritingWithCompletionHandler:^{ dispatch_semaphore_signal(done); }];
      dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 20 * NSEC_PER_SEC));
      ok = writer.status == AVAssetWriterStatusCompleted;
    }
    drop();
  }
  return ok;
}
