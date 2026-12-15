4_define([dali_version],[0.1.0])
AC_INIT([dali], [dali_version])
AM_INIT_AUTOMAKE([-Wall foreign])

AC_CONFIG_MACRO_DIR([m4])

AC_PROG_CXX
AC_PROG_LIBTOOL

AX_CXX_COMPILE_STDCXX([17], [noext], [mandatory])

m4_ifdef([AM_SILENT_RULES], [AM_SILENT_RULES([yes])])

LT_INIT

DALI_EXTENSION_VERSION=dali_version
AC_SUBST(DALI_EXTENSION_VERSION)

AC_ARG_WITH([tizen_55_or_greater],
            [AC_HELP_STRING([--with-tizen-55-or-greater],
                            [Use this conditional when Tizen version is 5.5 or greater])],
            [with_tizen_55_or_greater=yes],
            [with_tizen_55_or_greater=no])

AC_ARG_WITH([tizen_65_or_greater],
            [AC_HELP_STRING([--with-tizen-65-or-greater],
                            [Use this conditional when Tizen version is 6.5 or greater])],
            [with_tizen_65_or_greater=yes],
            [with_tizen_65_or_greater=no])

AC_ARG_WITH([tizen_90_or_greater],
            [AC_HELP_STRING([--with-tizen-90-or-greater],
                            [Use this conditional when Tizen version is 9.0 or greater])],
            [with_tizen_90_or_greater=yes],
            [with_tizen_90_or_greater=no])

AC_ARG_WITH([tizen_11_or_greater],
            [AC_HELP_STRING([--with-tizen-11-or-greater],
                            [Use this conditional when Tizen version is 11.0 or greater])],
            [with_tizen_11_or_greater=yes],
            [with_tizen_11_or_greater=no])

AC_ARG_ENABLE([debug],
              [AC_HELP_STRING([--enable-debug],
                              [Turns on debugging])],
              [enable_debug=$enableval],
              [enable_debug=no])

AC_ARG_ENABLE([video-player-plugin],
              [AS_HELP_STRING([--disable-video-player-plugin],
                              [Skip building the video player plugin])],
              [],
              [enable_video_player_plugin=yes])

AC_ARG_ENABLE([web-engine-plugin],
              [AC_HELP_STRING([--enable-web-engine-plugin],
                              [Turns on web engine plugin build])],
              [enable_web_engine_plugin=$enableval],
              [enable_web_engine_plugin=no])

AC_ARG_ENABLE([imageloader-extension],
              [AC_HELP_STRING([--enable-imageloader-extension],
                              [Turns on image loader extension build])],
              [enable_imageloader_extension=$enableval],
              [enable_imageloader_extension=no])

AC_ARG_ENABLE([rive-animation-view],
              [AC_HELP_STRING([--enable-rive-animation-view],
                              [Turns on Rive animation view build])],
              [enable_rive_animation_view=$enableval],
              [enable_rive_animation_view=yes])

PKG_CHECK_MODULES([DALI], [dali3-core dali3-adaptor])

AM_CONDITIONAL([USE_RIVE_ANIMATION_VIEW],
               [test "x$with_tizen_65_or_greater" = "xyes" &&
                test "x$enable_rive_animation_view" = "xyes"])

TIZEN_WAYLAND_BACKEND_INIT

AC_CONFIG_SUBDIRS(key)
if test "x$enable_video_player_plugin" = "xyes"; then
  AC_CONFIG_SUBDIRS(video-player)
fi

if test "x$enable_imageloader_extension" = "xyes"; then
AC_CONFIG_SUBDIRS(image-loader)
fi

if test "x$with_tizen_55_or_greater" = "xyes"; then
  AC_CONFIG_SUBDIRS(vector-animation-renderer)
  if test "x$enable_web_engine_plugin" = "xyes"; then
    AC_CONFIG_SUBDIRS(web-engine-chromium)
    AC_CONFIG_SUBDIRS(web-engine-lwe)
  fi
fi

if test "x$with_tizen_65_or_greater" = "xyes"; then
  AC_CONFIG_SUBDIRS(camera-player)
  AC_CONFIG_SUBDIRS(icu)
  if test "x$enable_rive_animation_view" = "xyes"; then
    AC_CONFIG_SUBDIRS(rive-animation-view)
  fi
fi

if test "x$with_tizen_11_or_greater" = "xyes"; then
  AC_CONFIG_SUBDIRS(media-frame-source)
fi

AC_CONFIG_SUBDIRS(dali-extension)

# The API major is in the package names (dali3-*). The headers install under
# include/dali<major>, beside a DALi 2.x that may be built from different
# code; the spec adds the 2.x name as a link when dali2 aliases are enabled.
dali_api_major=3
devincludepath=${includedir}/dali${dali_api_major}
AC_SUBST(devincludepath)

AC_CONFIG_FILES([
Makefile
dali3-extension.pc:dali-extension.pc.in
dali3-extension-rive-animation-view.pc:dali-extension-rive-animation-view.pc.in
])

AC_OUTPUT
