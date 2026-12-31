// What Mac apps ask of AppKit and Darling does not have yet. dynos-app loads this into each Mac app (DYLD_INSERT_LIBRARIES). Each part
// is there because an app stopped without it (tests/apps/mac-table.sh), and steps aside when Darling brings its own.
// Plain C with declarations of our own: no header and no library of Apple is needed to build it.
typedef void *id, *Class, *SEL, *IMP;
typedef const void *text;
extern void *dlsym(void *, const char *);
extern int strcmp(const char *, const char *), unsetenv(const char *);
#define EVERYWHERE ((void *)-2)

static Class (*class_named)(const char *);
static SEL (*sel)(const char *);
static id (*send)(id, SEL, ...);
static signed char (*add)(Class, SEL, IMP, const char *);
static id (*unknown_key)(id, SEL, text);
static id (*text_from)(id, SEL, id, unsigned long, id *);
static IMP bare_init;

// Qt draws the arrow of a combo box with a private part of macOS's own. nil draws nothing. (CMake, Pencil2D)
static id value_for_unknown_key(id self, SEL cmd, text key) {
    const char *name = key ? (const char *)send((id)key, sel("UTF8String")) : 0;
    return name && !strcmp(name, "_buttonCell") ? 0 : unknown_key(self, cmd, key);
}

// Qt asks a context for its format. (DB Browser for SQLite)
static id pixel_format(id self, SEL cmd) {
    void *(*get)(id, const char *, void **) = dlsym(EVERYWHERE, "object_getInstanceVariable");
    void *format = 0;
    (void)cmd;
    if (get) get(self, "_pixelFormat", &format);
    return format;
}

// A text from no address is no text, and no reason to stop. (TextMate)
static id text_from_address(id self, SEL cmd, id address, unsigned long encoding, id *error) {
    if (address) return text_from(self, cmd, address, encoding, error);
    send(self, sel("release"));
    if (error) *error = 0;
    return 0;
}

// A message on its way to another program is of no kind. (MacVim)
static signed char no(id self, SEL cmd, Class kind) { (void)self; (void)cmd; (void)kind; return 0; }

// The Touch Bar of a window's file: an empty item, where Darling's stub gives none and the whole window is lost. (MacDown)
static id empty_item(id self, SEL cmd, id coder) { (void)cmd; (void)coder; return ((id (*)(id, SEL))bare_init)(self, sel("init")); }

__attribute__((constructor)) static void more(void) {
    unsetenv("DYLD_INSERT_LIBRARIES");          // for the app alone, not for the programs that it starts
    class_named = dlsym(EVERYWHERE, "objc_getClass"); sel = dlsym(EVERYWHERE, "sel_registerName"); send = dlsym(EVERYWHERE, "objc_msgSend");
    add = dlsym(EVERYWHERE, "class_addMethod");
    void *(*method)(Class, SEL) = dlsym(EVERYWHERE, "class_getInstanceMethod");
    IMP (*replace)(void *, IMP) = dlsym(EVERYWHERE, "method_setImplementation"), (*imp)(Class, SEL) = dlsym(EVERYWHERE, "class_getMethodImplementation");
    void *(*variable)(Class, const char *) = dlsym(EVERYWHERE, "class_getInstanceVariable");
    Class (*make)(Class, const char *, unsigned long) = dlsym(EVERYWHERE, "objc_allocateClassPair"), c;
    void (*made)(Class) = dlsym(EVERYWHERE, "objc_registerClassPair"), *m;
    if (!class_named || !sel || !send || !add || !method || !replace || !imp || !variable || !make || !made) return;      // a program without Objective-C

    if ((c = class_named("NSObject"))) {
        bare_init = imp(c, sel("init"));
        if ((m = method(c, sel("valueForUndefinedKey:")))) {
            unknown_key = (id (*)(id, SEL, text))imp(c, sel("valueForUndefinedKey:"));
            replace(m, (IMP)value_for_unknown_key);
        }
    }
    if ((c = class_named("NSOpenGLContext"))) add(c, sel("pixelFormat"), (IMP)pixel_format, "@@:");
    if ((c = class_named("NSString")) && (m = method(c, sel("initWithContentsOfURL:encoding:error:")))) {
        text_from = (id (*)(id, SEL, id, unsigned long, id *))imp(c, sel("initWithContentsOfURL:encoding:error:"));
        replace(m, (IMP)text_from_address);
    }
    if ((c = class_named("__NSMessageBuilder"))) add(c, sel("isKindOfClass:"), (IMP)no, "c@:#");
    if ((c = class_named("NSCustomTouchBarItem")) && !variable(c, "_customizationLabel") && !add(c, sel("initWithCoder:"), (IMP)empty_item, "@@:@"))
        replace(method(c, sel("initWithCoder:")), (IMP)empty_item);
    // Interface Builder writes this name, with the hint that it is an NSCell. (Boop)
    if ((c = class_named("NSCell")) && !class_named("IBCustomCell") && (c = make(c, "IBCustomCell", 0))) made(c);
}
