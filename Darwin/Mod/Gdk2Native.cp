MODULE DarwinGdk2Native ["gdk2"];
IMPORT SYSTEM;
PROCEDURE [ccall] CairoCreate* ["gdk_cairo_create"] (drawable: SYSTEM.ADDRESS): SYSTEM.ADDRESS;
PROCEDURE [ccall] KeyvalToUnicode* ["gdk_keyval_to_unicode"] (key: INTEGER): INTEGER;
END DarwinGdk2Native.
