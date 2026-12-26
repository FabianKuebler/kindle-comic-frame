/* Stands in for Amazon's GUI while the frame runs: powerd ignores the power
 * button as "Splash screen is on" until the service com.lab126.kaf says
 * frameworkStarted = 1. KOReader does the same when it runs without the GUI.
 * start.sh starts it and ends it before the real GUI comes back.
 * Signatures: openlipc.h (github.com/Arkq/openlipc). */
#include <dlfcn.h>
#include <stdio.h>
#include <unistd.h>

typedef int (*getter)(void *lipc, const char *property, void *value, void *data);

static int started(void *lipc, const char *property, void *value, void *data)
{
    (void)lipc; (void)property; (void)data;
    *(int *)value = 1;
    return 0;
}

int main(void)
{
    void *library = dlopen("liblipc.so.1", RTLD_NOW);
    if (!library) { fprintf(stderr, "gui-standin: %s\n", dlerror()); return 1; }
    void *(*open_service)(const char *, int *) = (void *(*)(const char *, int *))dlsym(library, "LipcOpenEx");
    int (*add)(void *, const char *, getter, getter, void *) =
        (int (*)(void *, const char *, getter, getter, void *))dlsym(library, "LipcRegisterIntProperty");
    int code = -1;
    void *lipc = open_service && add ? open_service("com.lab126.kaf", &code) : NULL;
    if (lipc) code = add(lipc, "frameworkStarted", started, NULL, NULL);
    if (!lipc || code) { fprintf(stderr, "gui-standin: LIPC error %d\n", code); return 1; }
    for (;;) pause();       /* the library answers in its own thread */
}
