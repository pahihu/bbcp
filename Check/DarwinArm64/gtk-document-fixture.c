/* Headless GTK/GDK ABI witness, not a display server. Uses a real Cairo
 * image target to verify that the GTK expose bridge returns TRUE and
 * that CP presents the original TextView raster before each resize. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
typedef void *Surface;
typedef void *Context;
extern Surface cairo_image_surface_create(int,int,int);
extern Context cairo_create(Surface);
extern void cairo_surface_destroy(Surface);
extern void cairo_surface_flush(Surface);
extern unsigned char *cairo_image_surface_get_data(Surface);
extern int cairo_image_surface_get_stride(Surface);
extern int cairo_surface_status(Surface);
/* Keep real GObject as a dependency for Pango layout unrefs. */
extern void g_object_unref(void *);
void fixture_unref(void *p) { g_object_unref(p); }
#define REQUIRE(x) do { if (!(x)) abort(); } while (0)
typedef void (*Callback)(void);
typedef int (*Expose)(void *,void *,void *);
typedef void (*Destroy)(void *,void *);
static int win, area, event, w, h, pending, shown, frames;
static Surface target;
static Expose expose, keypress;
static Destroy destroy;
static void *expose_data, *key_data;
static int can_focus, focused;
int gtk_init_check(void *argc,void *argv) { REQUIRE(!argc && !argv); return 1; }
void *gtk_window_new(int kind) { REQUIRE(kind==0); return &win; }
void *gtk_drawing_area_new(void) { return &area; }
void gtk_window_set_title(void *p,const char *title) { REQUIRE(p==&win && title && *title); }
void gtk_window_set_default_size(void *p,int x,int y) { REQUIRE(p==&win); w=x; h=y; }
void gtk_container_add(void *p,void *a) { REQUIRE(p==&win && a==&area); }
unsigned long g_signal_connect_data(void *p,const char *name,Callback cb,void *data,void (*notify)(void *,void *),int flags) {
    REQUIRE(cb && !notify && !flags);
    if (p==&win) { REQUIRE(!strcmp(name,"destroy") && !data); destroy=(Destroy)cb; return 1; }
    REQUIRE(p==&area && data);
    if (!strcmp(name,"expose-event")) { expose=(Expose)cb; expose_data=data; return 2; }
    REQUIRE(!strcmp(name,"key-press-event"));
    keypress=(Expose)cb; key_data=data; return 3;
}
void gtk_widget_show_all(void *p) { REQUIRE(p==&win && expose && destroy && keypress && can_focus); shown=pending=1; }
void gtk_widget_set_can_focus(void *p,int can) { REQUIRE(p==&area && can); can_focus=1; }
void gtk_widget_add_events(void *p,int mask) { REQUIRE(p==&area && (mask&1024)); }
void gtk_widget_grab_focus(void *p) { REQUIRE(p==&area && shown && can_focus); focused=1; }
unsigned gdk_keyval_to_unicode(unsigned key) {
    if (key>=32 && key<=255) return key;
    if ((key&0xff000000U)==0x01000000U) return key&0xffffffU;
    return 0;
}
typedef struct {
    int32_t type; void *window; int8_t send_event; uint32_t time,state,keyval;
    int32_t length; char *string; uint16_t hardware_keycode; uint8_t group;
    unsigned is_modifier:1;
} KeyEvent;
void *gtk_widget_get_window(void *p) { REQUIRE(p==&area && shown); return &area; }
void gtk_widget_get_allocation(void *p,int *a) { REQUIRE(p==&area); a[0]=a[1]=0; a[2]=w; a[3]=h; }
void gtk_window_resize(void *p,int x,int y) { REQUIRE(p==&win && shown); w=x; h=y; pending=1; }
void gtk_widget_queue_draw(void *p) { REQUIRE(p==&area && shown); pending=1; }
Context gdk_cairo_create(void *p) { REQUIRE(p==&area && target); return cairo_create(target); }
int gtk_main_iteration_do(int block) {
    REQUIRE(!block && shown);
    if (pending) {
        pending=0;
        target=cairo_image_surface_create(0,w,h); REQUIRE(!cairo_surface_status(target));
        REQUIRE(expose(&area,&event,expose_data)==1);
        cairo_surface_flush(target);
        unsigned char *pixels=cairo_image_surface_get_data(target);
        int stride=cairo_image_surface_get_stride(target), ink=0, white=0;
        for (int y=0;y<h;y++) for (int x=0;x<w;x++) {
            uint32_t pixel; memcpy(&pixel,pixels+y*stride+4*x,4);
            ink+=pixel==0xff000000U; white+=pixel==0xffffffffU;
        }
        REQUIRE(ink>20 && white>w*h/2);
        cairo_surface_destroy(target); target=NULL; ++frames;
        if (frames==1) {
            REQUIRE(focused);
            KeyEvent k={0}; k.type=8; k.window=&area; k.keyval=0xff53;
            REQUIRE(keypress(&area,&k,key_data)==1); /* right at end */
            k.keyval='A'; k.state=4;
            REQUIRE(keypress(&area,&k,key_data)==0); /* unhandled shortcut */
            k.type=9;
            REQUIRE(keypress(&area,&k,key_data)==0); /* reject key release */
        }
    }
    return 0;
}
void gtk_widget_destroy(void *p) { REQUIRE(p==&win && shown && frames>=2 && !target); shown=0; destroy(p,NULL); }
void gtk_main(void) { abort(); }
void gtk_main_quit(void) { abort(); }
void *gtk_button_new_with_label(const char *s) { (void)s; abort(); }
