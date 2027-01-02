/* Pictures to look at, for src/play.blood: whatever the Mac can read, turned as the camera was held. */
#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>
#import <ImageIO/ImageIO.h>
#include <stdint.h>

static CGImageRef still;

/* 1: there is a picture, and neither side is longer than `most`. */
int32_t afna_still_open(const uint8_t *path, size_t len, uint64_t most) {
  @autoreleasepool {
    NSString *name = [[NSString alloc] initWithBytes:path length:len encoding:NSUTF8StringEncoding];
    if (!name || still) return 0;
    CGImageSourceRef from = CGImageSourceCreateWithURL((__bridge CFURLRef)[NSURL fileURLWithPath:name], NULL);
    if (!from) return 0;
    still = CGImageSourceCreateThumbnailAtIndex(from, CGImageSourceGetPrimaryImageIndex(from), (__bridge CFDictionaryRef)@{
      (id)kCGImageSourceCreateThumbnailFromImageAlways: @YES,
      (id)kCGImageSourceCreateThumbnailWithTransform: @YES,
      (id)kCGImageSourceThumbnailMaxPixelSize: @(most) });
    CFRelease(from);
  }
  return still != NULL;
}

uint64_t afna_still_width(void) { return still ? CGImageGetWidth(still) : 0; }
uint64_t afna_still_height(void) { return still ? CGImageGetHeight(still) : 0; }

/* Puts it into `px` as RGBA, not premultiplied. */
int32_t afna_still_take(uint8_t *px, size_t len) {
  size_t w = afna_still_width(), h = afna_still_height();
  if (!w || !h || len < w * h * 4) return 0;
  CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
  CGContextRef to = CGBitmapContextCreate(px, w, h, 8, w * 4, space, (CGBitmapInfo)kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
  CGColorSpaceRelease(space);
  if (!to) return 0;
  CGContextDrawImage(to, CGRectMake(0, 0, w, h), still);
  CGContextRelease(to);
  for (size_t i = 0; i < w * h * 4; i += 4) {
    unsigned a = px[i + 3];
    if (a && a < 255) for (size_t c = 0; c < 3; c++) { unsigned v = px[i + c] * 255u / a; px[i + c] = v > 255 ? 255 : (uint8_t)v; }
  }
  CGImageRelease(still);
  still = NULL;
  return 1;
}
