#ifndef BBCP_DARWIN_EDITOR_H
#define BBCP_DARWIN_EDITOR_H

#include <gtk/gtk.h>

void bb_editor_choose(GtkWindow *parent);
void bb_editor_open(GtkWindow *parent, const char *path);
gboolean bb_editor_close_all(void);

#endif
