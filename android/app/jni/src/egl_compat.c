#include <EGL/egl.h>

/* Android API 26 exposes eglGetDisplay but not eglGetPlatformDisplay[EXT].
 * The games only use the platform-display call in their desktop headless
 * runner, so forwarding to the default display is sufficient on Android. */
EGLDisplay EGLAPIENTRY eglGetPlatformDisplay(EGLenum platform,
                                              void *native_display,
                                              const EGLAttrib *attrib_list) {
    (void)platform;
    (void)attrib_list;
    return eglGetDisplay(native_display);
}
