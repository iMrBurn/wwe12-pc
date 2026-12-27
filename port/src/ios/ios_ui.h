// Look of the iPhone launcher: the PC launcher's (port/src/launcher/ui_style.h) as in the Android app
// (Ui.java): black, gold and red, slanted bars, big narrow titles with a red brush stroke, the logo over
// its flames. Pictures and font are android/game/art, put in the executable (cmake/ios.cmake), so the
// build needs nothing more in the app's bundle. Included by wwe12_launcher_ios.mm only.
#pragma once

#import <CoreText/CoreText.h>
#import <UIKit/UIKit.h>

#define W12_RGB(r, g, b) [UIColor colorWithRed:(r) / 255.0 green:(g) / 255.0 blue:(b) / 255.0 alpha:1.0]
#define W12_BG W12_RGB(14, 14, 16)
#define W12_SURFACE W12_RGB(22, 22, 25)
#define W12_SURFACE2 W12_RGB(34, 34, 39)
#define W12_LINE W12_RGB(58, 58, 63)
#define W12_GOLD W12_RGB(240, 190, 60)
#define W12_RED W12_RGB(200, 24, 34)
#define W12_INK W12_RGB(20, 20, 20)
#define W12_TEXT W12_RGB(242, 240, 235)
#define W12_SOFT W12_RGB(196, 194, 188)
#define W12_DIM W12_RGB(160, 155, 146)
#define W12_WARN W12_RGB(255, 191, 77)
#define W12_BAD W12_RGB(255, 115, 90)
#define W12_GOOD W12_RGB(140, 217, 115)

// ---- the art, in the executable ----

#define W12_ART(name, file)              \
  __asm__(".section __TEXT,__const\n"    \
          ".balign 16\n"                 \
          ".global _wwe12_art_" #name "_begin\n" \
          "_wwe12_art_" #name "_begin:\n"        \
          ".incbin \"" WWE12_ART_DIR "/" file "\"\n" \
          ".global _wwe12_art_" #name "_end\n"   \
          "_wwe12_art_" #name "_end:\n");        \
  extern "C" const unsigned char wwe12_art_##name##_begin[]; \
  extern "C" const unsigned char wwe12_art_##name##_end[];

W12_ART(font, "Anton-Regular.ttf")
W12_ART(flames, "flames.jpg")
W12_ART(logo, "logo.png")

#define W12_ART_DATA(name)                                                              \
  [NSData dataWithBytesNoCopy:(void*)wwe12_art_##name##_begin                           \
                       length:(NSUInteger)(wwe12_art_##name##_end - wwe12_art_##name##_begin) \
                 freeWhenDone:NO]

static UIImage* LogoPicture() {
  static UIImage* img = [UIImage imageWithData:W12_ART_DATA(logo)];
  return img;
}
static UIImage* FlamesPicture() {
  static UIImage* img = [UIImage imageWithData:W12_ART_DATA(flames)];
  return img;
}

// The titles' font: Anton (SIL Open Font License, THIRD_PARTY.md), close to the PC launcher's Impact.
static UIFont* Heading(CGFloat size) {
  static CTFontDescriptorRef anton = CTFontManagerCreateFontDescriptorFromData((__bridge CFDataRef)W12_ART_DATA(font));
  if (!anton) return [UIFont systemFontOfSize:size weight:UIFontWeightHeavy];
  CTFontRef font = CTFontCreateWithFontDescriptor(anton, size, nullptr);
  return (__bridge_transfer UIFont*)font;
}

// ---- shapes ----

// A parallelogram leaning like the PC launcher's bars.
static CGPathRef Slanted(CGRect b, CGFloat skew) {
  CGMutablePathRef p = CGPathCreateMutable();
  CGPathMoveToPoint(p, nullptr, CGRectGetMinX(b) + skew, CGRectGetMinY(b));
  CGPathAddLineToPoint(p, nullptr, CGRectGetMaxX(b), CGRectGetMinY(b));
  CGPathAddLineToPoint(p, nullptr, CGRectGetMaxX(b) - skew, CGRectGetMaxY(b));
  CGPathAddLineToPoint(p, nullptr, CGRectGetMinX(b), CGRectGetMaxY(b));
  CGPathCloseSubpath(p);
  return p;
}

@interface W12Button : UIButton
@property(nonatomic, strong) UIColor* fill;
@property(nonatomic) CGFloat barHeight;
@property(nonatomic) BOOL edge;  // a red strip along the left side (the home menu)
@end

@implementation W12Button {
  CAShapeLayer* _shape;
  CAShapeLayer* _strip;
}
- (CGSize)intrinsicContentSize {
  const CGSize s = [super intrinsicContentSize];
  return CGSizeMake(s.width + self.barHeight * 0.62 + 18.0, self.barHeight);
}
- (void)layoutSubviews {
  [super layoutSubviews];
  if (!_shape) {
    _shape = [CAShapeLayer layer];
    _strip = [CAShapeLayer layer];
    [self.layer insertSublayer:_shape atIndex:0];
    [self.layer insertSublayer:_strip atIndex:1];
  }
  const CGFloat skew = MIN(26.0, self.bounds.size.height * 0.31);
  CGPathRef path = Slanted(self.bounds, skew);
  _shape.path = path;
  CGPathRelease(path);
  _strip.hidden = !self.edge;
  CGPathRef strip = Slanted(CGRectMake(0, 0, skew + 4.0, self.bounds.size.height), skew);
  _strip.path = strip;
  CGPathRelease(strip);
  _strip.fillColor = W12_RED.CGColor;
  [self tint];
}
- (void)tint {
  _shape.fillColor = self.fill.CGColor;
  _shape.opacity = self.highlighted ? 0.6 : 1.0;
}
- (void)setHighlighted:(BOOL)on {
  [super setHighlighted:on];
  [self tint];
}
- (void)setEnabled:(BOOL)on {
  [super setEnabled:on];
  self.alpha = on ? 1.0 : 0.45;
}
@end

// gold = the main action; otherwise a dark bar.
static W12Button* Bar(NSString* title, CGFloat size, CGFloat height, UIColor* fill, UIColor* ink, void (^onTap)(void)) {
  W12Button* b = [W12Button buttonWithType:UIButtonTypeCustom];
  b.fill = fill;
  b.barHeight = height;
  [b setTitle:title forState:UIControlStateNormal];
  [b setTitleColor:ink forState:UIControlStateNormal];
  b.titleLabel.font = Heading(size);
  b.titleLabel.adjustsFontSizeToFitWidth = YES;
  b.titleLabel.minimumScaleFactor = 0.6;
  [b.heightAnchor constraintEqualToConstant:height].active = YES;
  if (onTap) [b addAction:[UIAction actionWithHandler:^(__kindof UIAction*) { onTap(); }] forControlEvents:UIControlEventTouchUpInside];
  return b;
}

// The background of the home page and of the pages: the flames low on black, faded upwards.
@interface W12Fire : UIView
- (instancetype)initWithStrength:(CGFloat)strength;
@end

@implementation W12Fire {
  UIImageView* _picture;
  CAGradientLayer* _fade;
}
- (instancetype)initWithStrength:(CGFloat)strength {
  if ((self = [super initWithFrame:CGRectZero])) {
    self.backgroundColor = W12_BG;
    self.clipsToBounds = YES;
    self.userInteractionEnabled = NO;
    _picture = [[UIImageView alloc] initWithImage:FlamesPicture()];
    _picture.contentMode = UIViewContentModeScaleAspectFill;
    _picture.alpha = strength;
    [self addSubview:_picture];
    _fade = [CAGradientLayer layer];
    _fade.colors = @[ (id)W12_BG.CGColor, (id)[W12_BG colorWithAlphaComponent:0.2].CGColor ];
    _fade.locations = @[ @0.15, @1.0 ];
    [self.layer addSublayer:_fade];
  }
  return self;
}
- (void)layoutSubviews {
  [super layoutSubviews];
  _picture.frame = self.bounds;
  _fade.frame = self.bounds;
}
@end
