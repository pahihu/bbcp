/* Test-only GTK2 ABI witness, not a GUI implementation. No libc dependency. */
typedef void (*Signal)(void *, void *);
static int win, button, state, quit;
static Signal closed, clicked;
static void *click_data;
static int same(const char *a,const char *b) {
    while (*a && *a==*b) { ++a; ++b; } return *a==*b;
}
#define REQUIRE(x) do { if (!(x)) __builtin_trap(); } while (0)
int gtk_init_check(void *argc,void *argv) {
    REQUIRE(!argc && !argv && !state);
#ifdef BBCP_NO_DISPLAY
    return 0;
#else
    state=1; return 1;
#endif
}
void *gtk_window_new(int kind) { REQUIRE(state==1 && kind==0); return &win; }
void gtk_window_set_title(void *w,const char *s) { REQUIRE(w==&win && same(s,"BBCP native ARM64")); }
void gtk_window_set_default_size(void *w,int x,int y) { REQUIRE(w==&win && x==420 && y==200); }
void *gtk_button_new_with_label(const char *s) { REQUIRE(same(s,"Close")); return &button; }
void gtk_container_add(void *w,void *b) { REQUIRE(w==&win && b==&button); }
unsigned long g_signal_connect_data(void *w,const char *s,Signal cb,void *data,void *destroy,int flags) {
    REQUIRE(cb && !destroy && !flags);
    if (w==&win) { REQUIRE(same(s,"destroy") && !data); closed=cb; return 1; }
    REQUIRE(w==&button && same(s,"clicked") && data==&win); clicked=cb; click_data=data; return 2;
}
void gtk_widget_show_all(void *w) { REQUIRE(w==&win && closed && clicked); state=2; }
void gtk_main_quit(void) { REQUIRE(state==3); quit=1; }
void gtk_widget_destroy(void *w) { REQUIRE(w==&win && state==3); closed(w,0); }
void gtk_main(void) { REQUIRE(state==2); state=3; clicked(&button,click_data); REQUIRE(quit); state=0; quit=0; }
