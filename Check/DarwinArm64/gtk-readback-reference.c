/* Native GTK2 reference. No BBCP dependency.
 * cc gtk-readback-reference.c $(pkg-config --cflags --libs gtk+-2.0) -o gtk-readback-reference
 */
#include <gtk/gtk.h>
#include <stdio.h>

static void sample(const char *label, GdkDrawable *d, int x, int y)
{
    GdkImage *im = gdk_drawable_get_image(d, x, y, 1, 1);
    GdkColormap *cm = gdk_drawable_get_colormap(d);
    if (!cm) cm = gdk_colormap_get_system();
    GdkPixbuf *pb = gdk_pixbuf_get_from_drawable(NULL, d, cm, x, y, 0, 0, 1, 1);
    printf("%s (%d,%d): GdkImage=", label, x, y);
    if (im) {
        printf("%lu", (unsigned long)gdk_image_get_pixel(im, 0, 0));
        g_object_unref(im);
    } else printf("NULL");
    if (pb) {
        const guchar *p = gdk_pixbuf_get_pixels(pb);
        printf(" RGB=%u,%u,%u\n", p[0], p[1], p[2]);
        g_object_unref(pb);
    } else puts(" RGB=NULL");
}

static void fill(GdkDrawable *d, GdkGC *gc, int white, int x, int y,
                 int w, int h)
{
    GdkColor c = {0, white ? 65535 : 0, white ? 65535 : 0, white ? 65535 : 0};
    GdkColormap *cm = gdk_colormap_get_system();
    gboolean ok = gdk_colormap_alloc_color(cm, &c, TRUE, TRUE);
    printf("alloc %s: ok=%d pixel=%u rgb=%u,%u,%u\n",
           white ? "white" : "black", ok, c.pixel, c.red, c.green, c.blue);
    gdk_gc_set_foreground(gc, &c);
    gdk_draw_rectangle(d, gc, TRUE, x, y, w, h);
}

int main(int argc, char **argv)
{
    if (!gtk_init_check(&argc, &argv)) return 1;
    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    GtkWidget *da = gtk_drawing_area_new();
    gtk_window_set_default_size(GTK_WINDOW(win), 160, 120);
    gtk_container_add(GTK_CONTAINER(win), da);
    gtk_widget_show_all(win);
    gtk_widget_show_now(win);
    for (int i=0; i<100 && gtk_events_pending(); ++i) gtk_main_iteration();
    GdkDrawable *d = GDK_DRAWABLE(da->window);
    int w,h;
    gdk_drawable_get_size(d, &w, &h);
    printf("GTK allocation=%dx%d drawable=%dx%d depth=%d\n",
           da->allocation.width, da->allocation.height, w,h,gdk_drawable_get_depth(d));
    GdkPixmap *p = gdk_pixmap_new(d,16,16,-1);
    if (!p) return 2;
    GdkGC *gc = gdk_gc_new(p);
    fill(GDK_DRAWABLE(p),gc,1,0,0,16,16);
    sample("Pixmap white",GDK_DRAWABLE(p),8,8);
    fill(GDK_DRAWABLE(p),gc,0,0,0,16,16);
    sample("Pixmap black",GDK_DRAWABLE(p),8,8);
    g_object_unref(gc); g_object_unref(p);
    gc=gdk_gc_new(d);
    GdkRectangle rect={0,0,160,120};
    gdk_window_begin_paint_rect(da->window,&rect);
    fill(d,gc,1,0,0,160,120);
    gdk_window_end_paint(da->window);
    gdk_flush();
    sample("Window white",d,10,10);
    fill(d,gc,0,10,10,30,30);
    gdk_flush();
    sample("Window direct black",d,20,20);
    rect.x=10; rect.y=10; rect.width=30; rect.height=30;
    gdk_window_begin_paint_rect(da->window,&rect);
    fill(d,gc,0,10,10,30,30);
    gdk_window_end_paint(da->window);
    gdk_flush();
    sample("Window buffered black",d,20,20);
    sample("Window outside",d,5,5);
    sample("Window alternate",d,40,40);
    g_object_unref(gc);
    gtk_widget_destroy(win);
    return 0;
}
