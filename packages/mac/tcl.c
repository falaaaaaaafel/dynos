// The framework Tcl 8.5, which came with macOS and does not come with Darling. An app that is linked with it does not start without it,
// also when it needs it for one thing only: Hex Fiend's binary templates. Here each function is there, and says that it cannot.
// The names are those of Tcl's public interface; nothing in here is from Tcl or from Apple.
typedef void *any;
static char none[8], result[] = "This needs Tcl, which Mac apps do not have on dynOS yet.";
static struct { any a[64]; } thing;             // stands for an interpreter and for every value
#define FAILS(name) int name(void) { return 1; }                     /* TCL_ERROR */
#define THING(name) any name(void) { return &thing; }
#define NOTHING(name) void name(void) {}
#define TEXT(name, what) char *name(void) { return what; }

extern void *malloc(unsigned long), *realloc(void *, unsigned long), free(void *);
void *Tcl_Alloc(unsigned n) { return malloc(n); }
void *Tcl_Realloc(void *p, unsigned n) { return realloc(p, n); }
void Tcl_Free(void *p) { free(p); }
void Tcl_GetTime(long *time) { time[0] = time[1] = 0; }
char *Tcl_GetStringFromObj(any o, int *n) { (void)o; if (n) *n = 0; return none; }
char *Tcl_GetByteArrayFromObj(any o, int *n) { (void)o; if (n) *n = 0; return none; }
int Tcl_GetCommandInfo(void) { return 0; }

THING(Tcl_CreateInterp) THING(Tcl_CreateObjCommand) THING(Tcl_GetReturnOptions) THING(Tcl_NewBooleanObj) THING(Tcl_NewByteArrayObj)
THING(Tcl_NewDoubleObj) THING(Tcl_NewIntObj) THING(Tcl_NewStringObj) THING(Tcl_NewWideIntObj) THING(Tcl_ObjPrintf)
FAILS(Tcl_Init) FAILS(Tcl_Eval) FAILS(Tcl_EvalFile) FAILS(Tcl_EvalObjEx) FAILS(Tcl_DictObjGet) FAILS(Tcl_GetDoubleFromObj)
FAILS(Tcl_GetIntFromObj) FAILS(Tcl_GetLongFromObj)
NOTHING(TclFreeObj) NOTHING(Tcl_AddErrorInfo) NOTHING(Tcl_AppendPrintfToObj) NOTHING(Tcl_AppendToObj) NOTHING(Tcl_DeleteInterp)
NOTHING(Tcl_LimitSetTime) NOTHING(Tcl_LimitTypeSet) NOTHING(Tcl_SetErrno) NOTHING(Tcl_SetObjResult) NOTHING(Tcl_WrongNumArgs)
TEXT(Tcl_GetString, none) TEXT(Tcl_GetStringResult, result)
