// avg <image>: average RGB of the central half of an image
#import <Foundation/Foundation.h>
#import <ImageIO/ImageIO.h>
int main(int argc, char **argv) { @autoreleasepool {
  CGImageSourceRef src = CGImageSourceCreateWithURL((__bridge CFURLRef)[NSURL fileURLWithPath:@(argv[1])], NULL);
  CGImageRef img = src ? CGImageSourceCreateImageAtIndex(src, 0, NULL) : NULL;
  if (!img) { printf("no image\n"); return 1; }
  size_t w = CGImageGetWidth(img), h = CGImageGetHeight(img);
  uint8_t *px = calloc(w * h, 4);
  CGContextRef c = CGBitmapContextCreate(px, w, h, 8, w * 4, CGColorSpaceCreateDeviceRGB(), kCGImageAlphaPremultipliedLast);
  CGContextDrawImage(c, CGRectMake(0, 0, w, h), img);
  double r = 0, g = 0, b = 0; long n = 0;
  for (size_t y = h / 4; y < 3 * h / 4; y++) for (size_t x = w / 4; x < 3 * w / 4; x++) { uint8_t *p = px + (y * w + x) * 4; r += p[0]; g += p[1]; b += p[2]; n++; }
  printf("%zux%zu avg %3.0f %3.0f %3.0f\n", w, h, r / n, g / n, b / n);
}}
