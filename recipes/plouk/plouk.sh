#!/bin/sh
# Plouk launcher (FreeLFS): what the AppImage's AppRun does, without FUSE. The bundled WebKitGTK looks
# for its helper processes relative to the working directory, so we start in /opt/plouk/usr.
A=/opt/plouk
export APPDIR=$A
export GTK_DATA_PREFIX=$A
export GTK_EXE_PREFIX=$A/usr
export GTK_PATH=$A/usr/lib/gtk-3.0
export GTK_IM_MODULE_FILE=$A/usr/lib/gtk-3.0/3.0.0/immodules.cache
export GDK_PIXBUF_MODULE_FILE=$A/usr/lib/gdk-pixbuf-2.0/2.10.0/loaders.cache
export GIO_MODULE_DIR=$A/usr/lib/gio/modules
export GI_TYPELIB_PATH=$A/usr/lib/girepository-1.0
export GSETTINGS_SCHEMA_DIR=$A/usr/share/glib-2.0/schemas
export XDG_DATA_DIRS="$A/usr/share:${XDG_DATA_DIRS:-/usr/local/share:/usr/share}"
export LD_LIBRARY_PATH="$A/usr/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
cd "$A/usr" || exit 1
exec "$A/usr/bin/plouk" "$@"
