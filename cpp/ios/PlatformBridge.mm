#import <UIKit/UIKit.h>
#import <Security/Security.h>
#include "PlatformBridge.h"
#include <string.h>
#include <atomic>

static std::atomic<int> g_openResult{-1}; // -1 ничего, 0 ошибка, 1 успех

void pf_get_device_id(char* out, size_t outSize) {
    NSDictionary* query = @{
        (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
        (__bridge id)kSecAttrService: @"aerix",
        (__bridge id)kSecAttrAccount: @"device",
        (__bridge id)kSecReturnData: @YES,
    };
    CFTypeRef item = NULL;
    NSString* idString = nil;
    if (SecItemCopyMatching((__bridge CFDictionaryRef)query, &item) == errSecSuccess) {
        NSData* data = (__bridge_transfer NSData*)item;
        idString = [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
    } else {
        idString = [[NSUUID UUID] UUIDString];
        NSDictionary* add = @{
            (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
            (__bridge id)kSecAttrService: @"aerix",
            (__bridge id)kSecAttrAccount: @"device",
            (__bridge id)kSecValueData: [idString dataUsingEncoding:NSUTF8StringEncoding],
            (__bridge id)kSecAttrAccessible: (__bridge id)kSecAttrAccessibleAfterFirstUnlockThisDeviceOnly,
        };
        SecItemAdd((__bridge CFDictionaryRef)add, NULL);
    }
    strncpy(out, idString.UTF8String, outSize - 1);
    out[outSize - 1] = 0;
}

void pf_system_version(char* out, size_t outSize) {
    strncpy(out, UIDevice.currentDevice.systemVersion.UTF8String, outSize - 1);
    out[outSize - 1] = 0;
}

bool pf_http_post_json(const char* url, const char* apiKey, const char* jsonBody,
                        char* out, size_t outSize) {
    NSURL* nsURL = [NSURL URLWithString:[NSString stringWithUTF8String:url]];
    if (!nsURL) return false;
    NSMutableURLRequest* req = [NSMutableURLRequest requestWithURL:nsURL];
    req.HTTPMethod = @"POST";
    req.timeoutInterval = 15;
    [req setValue:[NSString stringWithUTF8String:apiKey] forHTTPHeaderField:@"apikey"];
    [req setValue:@"application/json" forHTTPHeaderField:@"Content-Type"];
    req.HTTPBody = [NSData dataWithBytes:jsonBody length:strlen(jsonBody)];

    dispatch_semaphore_t sem = dispatch_semaphore_create(0);
    __block bool ok = false;
    NSURLSessionDataTask* task = [[NSURLSession sharedSession] dataTaskWithRequest:req
        completionHandler:^(NSData* data, NSURLResponse* response, NSError* error) {
            NSHTTPURLResponse* http = (NSHTTPURLResponse*)response;
            if (!error && http.statusCode == 200 && data) {
                NSString* text = [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
                strncpy(out, text.UTF8String, outSize - 1);
                out[outSize - 1] = 0;
                ok = true;
            }
            dispatch_semaphore_signal(sem);
        }];
    [task resume];
    dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, (int64_t)(20 * NSEC_PER_SEC)));
    return ok;
}

void pf_open_url(const char* url) {
    NSURL* nsURL = [NSURL URLWithString:[NSString stringWithUTF8String:url]];
    dispatch_async(dispatch_get_main_queue(), ^{
        [[UIApplication sharedApplication] openURL:nsURL options:@{}
            completionHandler:^(BOOL success) { g_openResult = success ? 1 : 0; }];
    });
}

bool pf_take_open_url_result(void) {
    int v = g_openResult.exchange(-1);
    return v == 1;
}

void pf_copy_to_clipboard(const char* text) {
    UIPasteboard.generalPasteboard.string = [NSString stringWithUTF8String:text];
}

void pf_haptic_success(void) {
    dispatch_async(dispatch_get_main_queue(), ^{
        UINotificationFeedbackGenerator* g = [UINotificationFeedbackGenerator new];
        [g notificationOccurred:UINotificationFeedbackTypeSuccess];
    });
}

void pf_haptic_error(void) {
    dispatch_async(dispatch_get_main_queue(), ^{
        UINotificationFeedbackGenerator* g = [UINotificationFeedbackGenerator new];
        [g notificationOccurred:UINotificationFeedbackTypeError];
    });
}

unsigned char* pf_rasterize_text(const char* utf8, float pointSize, int bold,
                                  int* outWidth, int* outHeight) {
    NSString* text = [NSString stringWithUTF8String:utf8];
    UIFont* font = bold ? [UIFont boldSystemFontOfSize:pointSize] : [UIFont systemFontOfSize:pointSize];
    NSDictionary* attrs = @{NSFontAttributeName: font, NSForegroundColorAttributeName: UIColor.whiteColor};
    CGSize size = [text sizeWithAttributes:attrs];
    int w = (int)ceil(size.width) + 2, h = (int)ceil(size.height) + 2;
    if (w <= 0 || h <= 0) { *outWidth = *outHeight = 0; return NULL; }

    unsigned char* buf = (unsigned char*)calloc((size_t)w * h * 4, 1);
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef ctx = CGBitmapContextCreate(buf, w, h, 8, w * 4, space,
        kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
    CGColorSpaceRelease(space);
    UIGraphicsPushContext(ctx);
    [text drawAtPoint:CGPointMake(1, 1) withAttributes:attrs];
    UIGraphicsPopContext();
    CGContextRelease(ctx);

    *outWidth = w; *outHeight = h;
    return buf;
}

void pf_free_buffer(unsigned char* buf) { free(buf); }

void pf_prompt_text(const char* title, const char* placeholder, bool secure,
                     pf_text_callback cb, void* user) {
    dispatch_async(dispatch_get_main_queue(), ^{
        UIAlertController* alert = [UIAlertController alertControllerWithTitle:[NSString stringWithUTF8String:title]
            message:nil preferredStyle:UIAlertControllerStyleAlert];
        [alert addTextFieldWithConfigurationHandler:^(UITextField* field) {
            field.placeholder = [NSString stringWithUTF8String:placeholder];
            field.secureTextEntry = secure;
            field.autocapitalizationType = UITextAutocapitalizationTypeNone;
            field.autocorrectionType = UITextAutocorrectionTypeNo;
        }];
        [alert addAction:[UIAlertAction actionWithTitle:@"OK" style:UIAlertActionStyleDefault
            handler:^(UIAlertAction* _){
                NSString* text = alert.textFields.firstObject.text ?: @"";
                cb(text.UTF8String, user);
            }]];
        [alert addAction:[UIAlertAction actionWithTitle:@"Отмена" style:UIAlertActionStyleCancel handler:nil]];
        UIWindow* window = UIApplication.sharedApplication.connectedScenes.allObjects.firstObject
            ? ((UIWindowScene*)UIApplication.sharedApplication.connectedScenes.allObjects.firstObject).windows.firstObject
            : nil;
        [window.rootViewController presentViewController:alert animated:YES completion:nil];
    });
}
