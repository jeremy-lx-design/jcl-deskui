#include "jcl_deskui.h"

#include <stdio.h>

#define CIMGUI_DEFINE_ENUMS_AND_STRUCTS
#include "cimgui.h"
#include "cimgui_impl.h"

#include <GLFW/glfw3.h> /* also includes the system GL header */

/*
 * Idle: AWAKE_S after the last input, stop drawing at the display rate. frame()
 * still runs about as often (MQTT and BLE are pumped from it), but the window is
 * only redrawn every IDLE_DRAW_S.
 */
#define AWAKE_S     1.0
#define IDLE_TICK_S 0.015
#define IDLE_DRAW_S 0.1

static double s_last_input;

static void   touch(void) { s_last_input = glfwGetTime(); }
static void   on_cursor(GLFWwindow *w, double x, double y) { (void)w, (void)x, (void)y, touch(); }
static void   on_button(GLFWwindow *w, int b, int a, int m) { (void)w, (void)b, (void)a, (void)m, touch(); }
static void   on_scroll(GLFWwindow *w, double x, double y) { (void)w, (void)x, (void)y, touch(); }
static void on_key(GLFWwindow *w, int k, int s, int a, int m) { (void)w, (void)k, (void)s, (void)a, (void)m, touch(); }
static void on_char(GLFWwindow *w, unsigned c) { (void)w, (void)c, touch(); }
static void on_flag(GLFWwindow *w, int f) { (void)w, (void)f, touch(); }
static void on_size(GLFWwindow *w, int x, int y) { (void)w, (void)x, (void)y, touch(); }
static void on_refresh(GLFWwindow *w) { (void)w, touch(); }

int         jcl_deskui_run(const jcl_deskui_cfg_t *cfg) {
    if (!glfwInit()) {
        fprintf(stderr, "glfwInit failed\n");
        return 1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#ifdef __APPLE__
    const char *glsl = "#version 150";
#else
    const char *glsl = "#version 130";
#endif

    float       scale = ImGui_ImplGlfw_GetContentScaleForMonitor(glfwGetPrimaryMonitor());
    GLFWwindow *win   = glfwCreateWindow((int)(cfg->width * scale), (int)(cfg->height * scale), cfg->title, NULL, NULL);
    if (!win) {
        fprintf(stderr, "window creation failed\n");
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(win);
    glfwSwapInterval(1);
    /* before the ImGui backend, which chains to these */
    glfwSetCursorPosCallback(win, on_cursor);
    glfwSetMouseButtonCallback(win, on_button);
    glfwSetScrollCallback(win, on_scroll);
    glfwSetKeyCallback(win, on_key);
    glfwSetCharCallback(win, on_char);
    glfwSetWindowFocusCallback(win, on_flag);
    glfwSetCursorEnterCallback(win, on_flag);
    glfwSetWindowIconifyCallback(win, on_flag);
    glfwSetFramebufferSizeCallback(win, on_size);
    glfwSetWindowRefreshCallback(win, on_refresh);

    igCreateContext(NULL);
    ImGuiIO *io = igGetIO_Nil();
    io->ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io->IniFilename = NULL;
    igStyleColorsDark(NULL);
    ImGuiStyle *style = igGetStyle();
    ImGuiStyle_ScaleAllSizes(style, scale);
    style->FontScaleDpi = scale;
    ImGui_ImplGlfw_InitForOpenGL(win, true);
    ImGui_ImplOpenGL3_Init(glsl);

    if (cfg->init) cfg->init(cfg->user);

    double next_draw = 0;
    touch();
    while (!glfwWindowShouldClose(win)) {
        /* a focused text field keeps its cursor blinking */
        if (glfwGetTime() - s_last_input < AWAKE_S || io->WantTextInput) glfwPollEvents();
        else glfwWaitEventsTimeout(IDLE_TICK_S);
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        igNewFrame();

        double now = glfwGetTime();
        cfg->frame(cfg->user, now);

        if (now - s_last_input >= AWAKE_S && !io->WantTextInput && now < next_draw) {
            igEndFrame();
            continue;
        }
        next_draw = now + IDLE_DRAW_S;
        igRender();
        int w, h;
        glfwGetFramebufferSize(win, &w, &h);
        glViewport(0, 0, w, h);
        glClearColor(0.1f, 0.1f, 0.12f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(igGetDrawData());
        glfwSwapBuffers(win);
    }

    if (cfg->shutdown) cfg->shutdown(cfg->user);
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    igDestroyContext(NULL);
    glfwDestroyWindow(win);
    glfwTerminate();
    return 0;
}
