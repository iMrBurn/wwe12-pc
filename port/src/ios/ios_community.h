// Community mods (DISCOVERY page), the read-only side: the same rules as the PC launcher's
// port/src/common/community_index.h and Android's CommunityIndex.java. The repository's index.json
// (format 1) is data from the outside: an entry is shown only when every field passes its check, never
// repaired; a mod made from a game disc (private) is listed like any other (the user's decision of
// 2026-12-27, docs/donnees_autorisees.md); paths stay inside the repository; a file must have the size and
// SHA-256 the index gives. HTTPS to raw.githubusercontent.com only, redirects refused, nothing is ever
// sent. The repository is written here, never typed by the player. Included by wwe12_launcher_ios.mm only.
#pragma once

#import <CommonCrypto/CommonDigest.h>
#import <Foundation/Foundation.h>

static const uint64_t kMaxIndex = 4ull << 20, kMaxMod = 50ull << 20, kMaxPreview = 64ull << 10, kMaxPicture = 2ull << 20;
static NSString* const kRepoName = @"WWE '12 community mods";
static NSString* const kRepo = @"https://raw.githubusercontent.com/iMrBurn/wwe12-community-mods/main";

@interface W12Entry : NSObject
@property(nonatomic, copy) NSString *ident, *name, *author, *version, *sha256, *url, *created, *updated, *about, *preview,
    *creator, *port, *notes;
@property(nonatomic, strong) NSArray<NSString*> *types, *tags, *pics;
@property(nonatomic) uint64_t size;
@property(nonatomic) double downloads, upvotes;
- (NSString*)date;
@end
@implementation W12Entry
- (NSString*)date { return self.updated.length ? self.updated : self.created; }
@end

@interface W12Index : NSObject
@property(nonatomic, strong) NSMutableArray<W12Entry*>* entries;
@property(nonatomic) int skipped, forModMaker;
@end
@implementation W12Index
@end

static BOOL Matches(NSString* s, NSString* pattern) {
  return [s rangeOfString:pattern options:NSRegularExpressionSearch].location != NSNotFound;
}

// Inside the repository: plain characters, no "..", no "\", no ":", not absolute, no empty part.
static BOOL SafePath(NSString* p) {
  if (p.length == 0 || p.length > 200 || !Matches(p, @"\\A[A-Za-z0-9._ ()+,/-]+\\z")) return NO;
  for (NSString* part in [p componentsSeparatedByString:@"/"])
    if (part.length == 0 || [part hasSuffix:@"."] || [part hasSuffix:@" "]) return NO;
  return YES;
}

static BOOL SafeId(NSString* ident) {
  return ident.length <= 80 && Matches(ident, @"\\A[A-Za-z0-9._-]+\\z") && ![ident isEqualToString:@"."] &&
         ![ident isEqualToString:@".."];
}

static NSString* Str(NSDictionary* o, NSString* key) {
  id v = o[key];
  return [v isKindOfClass:[NSString class]] ? v : @"";
}

static NSString* Clean(NSString* s, NSUInteger max) {
  NSString* t = [s stringByReplacingOccurrencesOfString:@"[\\x00-\\x09\\x0b-\\x1f]"
                                             withString:@" "
                                                options:NSRegularExpressionSearch
                                                  range:NSMakeRange(0, s.length)];
  if (t.length <= max) return t;
  return [t substringToIndex:CFStringIsSurrogateHighCharacter([t characterAtIndex:max - 1]) ? max - 1 : max];
}

static NSArray<NSString*>* Strs(NSDictionary* o, NSString* key) {
  NSMutableArray* out = [NSMutableArray array];
  id a = o[key];
  if ([a isKindOfClass:[NSArray class]])
    for (id v in (NSArray*)a)
      if ([v isKindOfClass:[NSString class]]) [out addObject:v];
  return out;
}

static double Num(NSDictionary* o, NSString* key) {
  id v = o[key];
  return [v isKindOfClass:[NSNumber class]] ? [v doubleValue] : 0;
}

// One entry of the index, or nil when a field is refused.
static W12Entry* ReadEntry(id item) {
  if (![item isKindOfClass:[NSDictionary class]]) return nil;
  NSDictionary* o = item;
  NSCharacterSet* space = [NSCharacterSet whitespaceAndNewlineCharacterSet];
  W12Entry* e = [[W12Entry alloc] init];
  e.ident = Str(o, @"id");
  e.name = [Clean(Str(o, @"name"), 80) stringByTrimmingCharactersInSet:space];
  if (!SafeId(e.ident) || e.name.length == 0) return nil;
  e.author = Clean(Str(o, @"author"), 60);
  e.version = Clean(Str(o, @"version"), 24);
  NSArray<NSString*>* types = Strs(o, @"types");
  if (types.count == 0 && Str(o, @"type").length) types = @[ Str(o, @"type") ];
  if (types.count == 0 || types.count > 8) return nil;
  NSMutableArray* lowered = [NSMutableArray array];
  for (NSString* t in types) [lowered addObject:[Clean(t, 24) lowercaseString]];
  e.types = lowered;
  NSMutableArray* tags = [NSMutableArray array];
  for (NSString* t in Strs(o, @"tags"))
    if (tags.count < 16) [tags addObject:Clean(t, 30)];
  e.tags = tags;
  const double size = Num(o, @"size");
  if (!(size > 0 && size <= kMaxMod)) return nil;
  e.size = (uint64_t)size;
  e.sha256 = [Str(o, @"sha256") lowercaseString];
  e.url = Str(o, @"url");
  if (!Matches(e.sha256, @"\\A[0-9a-f]{64}\\z") || !SafePath(e.url)) return nil;
  NSString* url = [e.url lowercaseString];
  if (![url hasSuffix:[lowered containsObject:@"caw"] ? @".wwe12caw" : [lowered containsObject:@"logo"] ? @".wwe12logo" : @".svrmod"])
    return nil;
  e.downloads = MAX(0, Num(o, @"downloads"));
  e.upvotes = MAX(0, Num(o, @"upvotes"));
  NSString* created = Str(o, @"created");
  e.created = Clean(created.length ? created : Str(o, @"date"), 32);
  e.updated = Clean(Str(o, @"updated"), 32);
  e.about = Clean(Str(o, @"description"), 2000);
  e.creator = Clean(Str(o, @"original_creator"), 60);
  e.port = Clean(Str(o, @"port_version"), 24);
  e.notes = Clean(Str(o, @"notes"), 400);
  e.preview = Str(o, @"preview");
  if (!SafePath(e.preview) || Num(o, @"preview_size") > kMaxPreview) e.preview = @"";  // no picture, still listed
  NSMutableArray* pics = [NSMutableArray array];
  if (SafePath(Str(o, @"picture"))) [pics addObject:Str(o, @"picture")];
  for (NSString* p in Strs(o, @"pics"))
    if (SafePath(p) && pics.count < 4) [pics addObject:p];
  e.pics = pics;
  return e;
}

// nil when the list is not readable.
static W12Index* ParseIndex(NSData* json) {
  id root = json ? [NSJSONSerialization JSONObjectWithData:json options:0 error:nil] : nil;
  if (![root isKindOfClass:[NSDictionary class]] || Num(root, @"format") != 1 ||
      ![root[@"entries"] isKindOfClass:[NSArray class]])
    return nil;
  W12Index* out = [[W12Index alloc] init];
  out.entries = [NSMutableArray array];
  NSMutableSet* seen = [NSMutableSet set];
  for (id item in (NSArray*)root[@"entries"]) {
    W12Entry* e = seen.count < 2000 ? ReadEntry(item) : nil;
    if (!e || [seen containsObject:e.ident]) {
      out.skipped++;
      continue;
    }
    [seen addObject:e.ident];
    if ([e.types containsObject:@"caw"] || [e.types containsObject:@"logo"]) out.forModMaker++;
    else [out.entries addObject:e];
  }
  return out;
}

// ---- reading a file of the repository ----

// One download: no redirect followed, cut as soon as it is longer than allowed.
@interface W12Fetch : NSObject <NSURLSessionDataDelegate>
@property(nonatomic) uint64_t max;
@property(nonatomic, strong) NSMutableData* data;
@property(nonatomic, copy) NSString* problem;
@property(nonatomic, copy) void (^progress)(uint64_t done);
@property(nonatomic, strong) dispatch_semaphore_t finished;
@end

@implementation W12Fetch
- (void)URLSession:(NSURLSession*)session task:(NSURLSessionTask*)task willPerformHTTPRedirection:(NSHTTPURLResponse*)response
        newRequest:(NSURLRequest*)request completionHandler:(void (^)(NSURLRequest*))handler {
  handler(nil);
}
- (void)URLSession:(NSURLSession*)session dataTask:(NSURLSessionDataTask*)task didReceiveResponse:(NSURLResponse*)response
 completionHandler:(void (^)(NSURLSessionResponseDisposition))handler {
  const NSInteger code = [response isKindOfClass:[NSHTTPURLResponse class]] ? ((NSHTTPURLResponse*)response).statusCode : 0;
  if (code != 200) self.problem = [NSString stringWithFormat:@"GitHub answered HTTP %ld.", (long)code];
  else if (response.expectedContentLength > (long long)self.max) self.problem = @"The file is too big.";
  handler(self.problem ? NSURLSessionResponseCancel : NSURLSessionResponseAllow);
}
- (void)URLSession:(NSURLSession*)session dataTask:(NSURLSessionDataTask*)task didReceiveData:(NSData*)data {
  if (self.data.length + data.length > self.max) {
    self.problem = @"The file is too big.";
    [task cancel];
    return;
  }
  [self.data appendData:data];
  if (self.progress) self.progress(self.data.length);
}
- (void)URLSession:(NSURLSession*)session task:(NSURLSessionTask*)task didCompleteWithError:(NSError*)error {
  if (error && !self.problem) self.problem = @"No connection, or GitHub did not answer in time.";
  dispatch_semaphore_signal(self.finished);
}
@end

// For tests: Documents/discovery_test/ is read instead of the network (never both).
static NSString* TestFolder() {
  NSString* d = [NSHomeDirectory() stringByAppendingPathComponent:@"Documents/discovery_test"];
  return [[NSFileManager defaultManager] fileExistsAtPath:[d stringByAppendingPathComponent:@"index.json"]] ? d : nil;
}
static NSString* RepoName() { return TestFolder() ? @"Test repository (local folder)" : kRepoName; }

// The file, at most max bytes; nil with the reason in *problem. Not on the main thread.
static NSData* Fetch(NSString* rel, uint64_t max, NSString** problem, void (^progress)(uint64_t)) {
  if (!SafePath(rel)) {
    if (problem) *problem = @"Unsafe path.";
    return nil;
  }
  if (NSString* test = TestFolder()) {
    NSData* d = [NSData dataWithContentsOfFile:[test stringByAppendingPathComponent:rel]];
    if (!d || d.length > max) {
      if (problem) *problem = @"The test file is missing or too big.";
      return nil;
    }
    return d;
  }
  W12Fetch* f = [[W12Fetch alloc] init];
  f.max = max;
  f.data = [NSMutableData data];
  f.progress = progress;
  f.finished = dispatch_semaphore_create(0);
  NSURLSessionConfiguration* cfg = [NSURLSessionConfiguration ephemeralSessionConfiguration];
  cfg.timeoutIntervalForRequest = 30;
  NSURLSession* session = [NSURLSession sessionWithConfiguration:cfg delegate:f delegateQueue:nil];
  NSString* escaped = [rel stringByReplacingOccurrencesOfString:@" " withString:@"%20"];
  NSMutableURLRequest* request =
      [NSMutableURLRequest requestWithURL:[NSURL URLWithString:[NSString stringWithFormat:@"%@/%@", kRepo, escaped]]];
  [request setValue:@"WWE12-PC-Discovery" forHTTPHeaderField:@"User-Agent"];
  [[session dataTaskWithRequest:request] resume];
  dispatch_semaphore_wait(f.finished, DISPATCH_TIME_FOREVER);
  [session finishTasksAndInvalidate];
  if (f.problem) {
    if (problem) *problem = f.problem;
    return nil;
  }
  return f.data;
}

static NSString* Sha256(NSData* data) {
  unsigned char hash[CC_SHA256_DIGEST_LENGTH];
  CC_SHA256(data.bytes, (CC_LONG)data.length, hash);
  NSMutableString* hex = [NSMutableString string];
  for (int i = 0; i < CC_SHA256_DIGEST_LENGTH; ++i) [hex appendFormat:@"%02x", hash[i]];
  return hex;
}

// The mod's file, checked against the index (size and SHA-256).
static NSData* DownloadEntry(W12Entry* e, NSString** problem, void (^progress)(uint64_t)) {
  NSData* d = Fetch(e.url, e.size, problem, progress);
  if (!d) return nil;
  if (d.length != e.size) {
    if (problem) *problem = @"The file does not have the size the list gives.";
    return nil;
  }
  if (![Sha256(d) isEqualToString:e.sha256]) {
    if (problem) *problem = @"The file is not the one of the list (SHA-256).";
    return nil;
  }
  return d;
}
