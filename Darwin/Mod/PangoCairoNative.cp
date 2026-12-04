MODULE DarwinPangoCairoNative ["pangocairo"];
IMPORT SYSTEM;
PROCEDURE [ccall] DefaultMap* ["pango_cairo_font_map_get_default"] (): SYSTEM.ADDRESS;
PROCEDURE [ccall] SetResolution* ["pango_cairo_context_set_resolution"] (context: SYSTEM.ADDRESS; dpi: REAL);
PROCEDURE [ccall] ShowLayout* ["pango_cairo_show_layout"] (cr,layout: SYSTEM.ADDRESS);
END DarwinPangoCairoNative.
