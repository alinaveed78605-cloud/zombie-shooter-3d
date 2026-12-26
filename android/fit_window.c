
// Added to raylib's Android file by build3d.sh: follows the window when the screen is turned.
void AndroidFitWindow(void)
{
    EGLint w = 0, h = 0;
    if ((platform.surface == EGL_NO_SURFACE) || !eglQuerySurface(platform.device, platform.surface, EGL_WIDTH, &w) || !eglQuerySurface(platform.device, platform.surface, EGL_HEIGHT, &h)) return;
    if ((w <= 0) || (h <= 0) || ((w == CORE.Window.screen.width) && (h == CORE.Window.screen.height))) return;
    rlDrawRenderBatchActive();
    CORE.Window.display.width = CORE.Window.screen.width = CORE.Window.render.width = CORE.Window.currentFbo.width = w;
    CORE.Window.display.height = CORE.Window.screen.height = CORE.Window.render.height = CORE.Window.currentFbo.height = h;
    CORE.Window.renderOffset.x = CORE.Window.renderOffset.y = 0;
    rlSetFramebufferWidth(w); rlSetFramebufferHeight(h); SetupViewport(w, h);
    TRACELOG(LOG_WARNING, "GAME: screen now %i x %i", w, h);
}
