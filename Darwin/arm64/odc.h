#ifndef BBCP_DARWIN_ODC_H
#define BBCP_DARWIN_ODC_H

#include <glib.h>

typedef struct BbOdc BbOdc;

/* Opens the top-level text of a BlackBox document. The original store
 * graph is retained while editing text runs. */
BbOdc *bb_odc_open(const char *path, GError **error);
void bb_odc_free(BbOdc *doc);
const char *bb_odc_text(const BbOdc *doc);
gboolean bb_odc_editable(const BbOdc *doc);
gboolean bb_odc_styled(const BbOdc *doc);
gboolean bb_odc_save(const BbOdc *doc, const char *path, const char *utf8, GError **error);

#endif
