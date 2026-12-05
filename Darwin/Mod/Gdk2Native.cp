MODULE DarwinGdk2Native ["gdk2"];
IMPORT SYSTEM;
PROCEDURE [ccall] CairoCreate* ["gdk_cairo_create"] (drawable: SYSTEM.ADDRESS): SYSTEM.ADDRESS;
END DarwinGdk2Native.
