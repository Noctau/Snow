#pragma once
#import <Cocoa/Cocoa.h>
#import <CoreImage/CoreImage.h>
#import <ImageIO/ImageIO.h>
#import <Vision/Vision.h>

// Decode at thumbnail size before segmentation. Keep the result locally so that
// moving the original photo does not break the next launch.
static NSImage *importPicture(NSURL *url, NSString *name, BOOL isolate) {
  CGImageSourceRef source =
      CGImageSourceCreateWithURL((__bridge CFURLRef)url, nullptr);
  if (!source)
    return nil;
  NSDictionary *options = @{
    (id)kCGImageSourceCreateThumbnailFromImageAlways : @YES,
    (id)kCGImageSourceCreateThumbnailWithTransform : @YES,
    (id)kCGImageSourceThumbnailMaxPixelSize : @512
  };
  CGImageRef image = CGImageSourceCreateThumbnailAtIndex(
      source, 0, (__bridge CFDictionaryRef)options);
  CFRelease(source);
  if (!image)
    return nil;
  if (@available(macOS 14, *)) {
    if (isolate) {
      VNImageRequestHandler *handler =
          [[VNImageRequestHandler alloc] initWithCGImage:image options:@{}];
      VNGenerateForegroundInstanceMaskRequest *request =
          [VNGenerateForegroundInstanceMaskRequest new];
      if ([handler performRequests:@[ request ] error:nil]) {
        VNInstanceMaskObservation *observation = request.results.firstObject;
        if (observation.allInstances.count) {
          CVPixelBufferRef buffer = [observation
              generateMaskedImageOfInstances:observation.allInstances
                          fromRequestHandler:handler
                    croppedToInstancesExtent:YES
                                       error:nil];
          if (buffer) {
            CIImage *cutout = [CIImage imageWithCVPixelBuffer:buffer];
            CGImageRef result = [[CIContext contextWithOptions:nil]
                createCGImage:cutout
                     fromRect:cutout.extent];
            if (result) {
              CGImageRelease(image);
              image = result;
            }
            CVPixelBufferRelease(buffer);
          }
        }
      }
    }
  }
  NSBitmapImageRep *rep = [[NSBitmapImageRep alloc] initWithCGImage:image];
  CGImageRelease(image);
  NSData *png =
      [rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
  NSURL *dir = [[NSFileManager.defaultManager
                    URLsForDirectory:NSApplicationSupportDirectory
                           inDomains:NSUserDomainMask]
                    .firstObject URLByAppendingPathComponent:@"com.noctau.snow"
                                                 isDirectory:YES];
  if (![NSFileManager.defaultManager createDirectoryAtURL:dir
                              withIntermediateDirectories:YES
                                               attributes:nil
                                                    error:nil])
    return nil;
  NSURL *file = [dir
      URLByAppendingPathComponent:[name stringByAppendingPathExtension:@"png"]];
  if (![png writeToURL:file options:NSDataWritingAtomic error:nil])
    return nil;
  [NSUserDefaults.standardUserDefaults setObject:file.path forKey:name];
  return [[NSImage alloc] initWithData:png];
}
