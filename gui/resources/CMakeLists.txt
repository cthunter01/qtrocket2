# The resources of QtRocket_gui (icons, ...), compiled into the library: only through this qt_add_resources() call,
# which builds an object library that every program linking QtRocket_gui gets, so no Q_INIT_RESOURCE() is needed.
# Never a .qrc file with AUTORCC: in a static library it builds, but its files are missing at run time (the linker
# drops its static initialiser). Resource paths are case-sensitive: file names in lower case. List each file, in
# alphabetical order; the origin and licence of each set go into a README.md beside them and into NOTICE.
# icons/ (icons/README.md): actions/ the SVG icons of the actions, the tree and the figure (util/Icons), components/
# the component icons (util/ComponentIcons), app/ the window icons and the About and License dialogs' logo, spheres/
# the expression builder's LEDs (util/Icons), status/ and events/ the simulations' raster icons (util/SimulationIcons).
# Each file is at :/<its path here>.
# shaders/ (shaders/README.md): OpenRocket's GLSL programs of the 3D view (Milestone 6), verbatim but for one
# attribution comment before '#version', at :/shaders/<its path here> (:/shaders/vertex.glsl,
# :/shaders/post/fxaa_fragment.glsl, ...).
# textures/ (textures/README.md): OpenRocket's built-in textures, which the 3D view draws for the default appearances
# (rocket/DefaultAppearance), byte for byte. Each is at ':/textures' followed by its ResourceDecalImage name (Java's
# resource path, DefaultAppearance's Texture::resourceName): "/datafiles/textures/balsa.jpg" is
# :/textures/datafiles/textures/balsa.jpg.
# licenses/: the licence texts the License dialog shows (util/LicenseTexts), each embedded from where it is in the
# repository (it stays there) under the alias set here: Qt refuses a file outside this directory without a
# QT_RESOURCE_ALIAS. QtRocket's LICENSE (GPL-3.0), its NOTICE (OpenRocket's and the third-party notices), the
# LICENSE of the bundled component database (Apache-2.0) and that of the DejaVu fonts below, and of packaging/licenses/
# the LGPL-3.0, Qt's licence, and the notices of the third-party parts of Qt; listed last.
# fonts/: the fonts of the printed pages (print/PdfFonts), the bytes of data/fonts/dejavu/, embedded from there under
# an alias too: DejaVu Sans, of the templates' and the charts' texts, and DejaVu Serif, of the reports' own.
set_source_files_properties("${PROJECT_SOURCE_DIR}/LICENSE" PROPERTIES QT_RESOURCE_ALIAS licenses/license.txt)
set_source_files_properties("${PROJECT_SOURCE_DIR}/NOTICE" PROPERTIES QT_RESOURCE_ALIAS licenses/notice.txt)
set_source_files_properties("${PROJECT_SOURCE_DIR}/data/components/database/LICENSE"
    PROPERTIES QT_RESOURCE_ALIAS licenses/openrocket-database-license.txt)
set_source_files_properties("${PROJECT_SOURCE_DIR}/data/fonts/dejavu/LICENSE"
    PROPERTIES QT_RESOURCE_ALIAS licenses/dejavu-fonts-license.txt)
set_source_files_properties("${PROJECT_SOURCE_DIR}/packaging/licenses/LGPL-3.0.txt"
    PROPERTIES QT_RESOURCE_ALIAS licenses/lgpl-3.0.txt)
set_source_files_properties("${PROJECT_SOURCE_DIR}/packaging/licenses/QT-THIRD-PARTY-NOTICES.txt"
    PROPERTIES QT_RESOURCE_ALIAS licenses/qt-third-party-notices.txt)
set_source_files_properties("${PROJECT_SOURCE_DIR}/data/fonts/dejavu/DejaVuSans.ttf"
    PROPERTIES QT_RESOURCE_ALIAS fonts/dejavu-sans.ttf)
set_source_files_properties("${PROJECT_SOURCE_DIR}/data/fonts/dejavu/DejaVuSerif.ttf"
    PROPERTIES QT_RESOURCE_ALIAS fonts/dejavu-serif.ttf)
qt_add_resources(QtRocket_gui "gui_resources"
    PREFIX "/"
    FILES
    icons/actions/arrow-big-down-dash.svg
    icons/actions/arrow-big-up-dash.svg
    icons/actions/ban.svg
    icons/actions/bookmark-check.svg
    icons/actions/bug.svg
    icons/actions/camera.svg
    icons/actions/cd-override.svg
    icons/actions/cg-override.svg
    icons/actions/chart-spline.svg
    icons/actions/circle-alert-filled.svg
    icons/actions/circle-check.svg
    icons/actions/circle-x.svg
    icons/actions/clipboard-paste.svg
    icons/actions/cog.svg
    icons/actions/copy-plus.svg
    icons/actions/copy.svg
    icons/actions/dispersion.svg
    icons/actions/ellipsis-vertical.svg
    icons/actions/export.svg
    icons/actions/eye-off.svg
    icons/actions/eye.svg
    icons/actions/file-clock.svg
    icons/actions/file-cog.svg
    icons/actions/file-image.svg
    icons/actions/file-info.svg
    icons/actions/file-plus-corner.svg
    icons/actions/file.svg
    icons/actions/image-plus.svg
    icons/actions/import.svg
    icons/actions/info-filled.svg
    icons/actions/info.svg
    icons/actions/lock-open.svg
    icons/actions/lock.svg
    icons/actions/magnet-click.svg
    icons/actions/magnet-filled.svg
    icons/actions/monitor-cog.svg
    icons/actions/move.svg
    icons/actions/play-filled.svg
    icons/actions/power.svg
    icons/actions/printer.svg
    icons/actions/redo.svg
    icons/actions/refresh-ccw.svg
    icons/actions/rename.svg
    icons/actions/rotate-cw.svg
    icons/actions/ruler-dimension-line.svg
    icons/actions/save-as.svg
    icons/actions/save.svg
    icons/actions/scale.svg
    icons/actions/scaling.svg
    icons/actions/scissors.svg
    icons/actions/sheet.svg
    icons/actions/square-pen.svg
    icons/actions/trash.svg
    icons/actions/triangle-alert-filled.svg
    icons/actions/undo.svg
    icons/actions/weight.svg
    icons/actions/zoom-fit.svg
    icons/actions/zoom-in.svg
    icons/actions/zoom-out.svg
    icons/app/icon-016.png
    icons/app/icon-048.png
    icons/app/icon-064.png
    icons/app/icon-128.png
    icons/app/icon-256.png
    icons/components/altimeter-small.png
    icons/components/altimeter_dark-small.png
    icons/components/battery-small.png
    icons/components/battery_dark-small.png
    icons/components/bodytube-large.png
    icons/components/bodytube-small.png
    icons/components/boosters-large.png
    icons/components/boosters-small.png
    icons/components/bulkhead-large.png
    icons/components/bulkhead-small.png
    icons/components/centeringring-large.png
    icons/components/centeringring-small.png
    icons/components/deployment-charge-small.png
    icons/components/deployment-charge_dark-small.png
    icons/components/ellipticalfin-large.png
    icons/components/ellipticalfin-small.png
    icons/components/ellipticalfin_dark-large.png
    icons/components/ellipticalfin_dark-small.png
    icons/components/engineblock-large.png
    icons/components/engineblock-small.png
    icons/components/flight-comp-small.png
    icons/components/flight-comp_dark-small.png
    icons/components/freeformfin-large.png
    icons/components/freeformfin-small.png
    icons/components/freeformfin_dark-large.png
    icons/components/freeformfin_dark-small.png
    icons/components/innertube-large.png
    icons/components/innertube-small.png
    icons/components/launchlug-large.png
    icons/components/launchlug-small.png
    icons/components/launchlug_dark-large.png
    icons/components/launchlug_dark-small.png
    icons/components/mass-large.png
    icons/components/mass-small.png
    icons/components/mass_dark-large.png
    icons/components/mass_dark-small.png
    icons/components/nosecone-large.png
    icons/components/nosecone-small.png
    icons/components/parachute-large.png
    icons/components/parachute-small.png
    icons/components/parachute_dark-large.png
    icons/components/parachute_dark-small.png
    icons/components/payload-small.png
    icons/components/pods-large.png
    icons/components/pods-small.png
    icons/components/pods_dark-large.png
    icons/components/pods_dark-small.png
    icons/components/railbutton-large.png
    icons/components/railbutton-small.png
    icons/components/recovery-hardware-small.png
    icons/components/recovery-hardware_dark-small.png
    icons/components/shockcord-large.png
    icons/components/shockcord-small.png
    icons/components/shockcord_dark-large.png
    icons/components/shockcord_dark-small.png
    icons/components/stage-large.png
    icons/components/stage-small.png
    icons/components/streamer-large.png
    icons/components/streamer-small.png
    icons/components/streamer_dark-large.png
    icons/components/streamer_dark-small.png
    icons/components/tracker-small.png
    icons/components/tracker_dark-small.png
    icons/components/transition-large.png
    icons/components/transition-small.png
    icons/components/trapezoidfin-large.png
    icons/components/trapezoidfin-small.png
    icons/components/tubecoupler-large.png
    icons/components/tubecoupler-small.png
    icons/components/tubefin-large.png
    icons/components/tubefin-small.png
    icons/events/event-apogee.png
    icons/events/event-burnout.png
    icons/events/event-ejection-charge.png
    icons/events/event-exception.png
    icons/events/event-ground-hit.png
    icons/events/event-ignition.png
    icons/events/event-launch.png
    icons/events/event-launchrod.png
    icons/events/event-liftoff.png
    icons/events/event-recovery-device-deployment.png
    icons/events/event-simulation-end.png
    icons/events/event-stage-separation.png
    icons/events/event-tumble.png
    icons/spheres/green-16x16.png
    icons/spheres/red-16x16.png
    icons/status/refresh.png
    icons/status/sim_cantrun.png
    icons/status/tick.png
    icons/status/warning_high.png
    icons/status/warning_low.png
    icons/status/warning_normal.png
    shaders/billboard_fragment.glsl
    shaders/billboard_vertex.glsl
    shaders/fragment.glsl
    shaders/post/ambient_occlusion_fragment.glsl
    shaders/post/fxaa_fragment.glsl
    shaders/post/fxaa_vertex.glsl
    shaders/post/outline_fragment.glsl
    shaders/post/outline_vertex.glsl
    shaders/post/screen_quad_fragment.glsl
    shaders/post/screen_quad_vertex.glsl
    shaders/post/transparency_composite_fragment.glsl
    shaders/shadow_fragment.glsl
    shaders/shadow_vertex.glsl
    shaders/vertex.glsl
    textures/datafiles/textures/balsa.jpg
    textures/datafiles/textures/chute.jpg
    textures/datafiles/textures/hardboard.jpg
    textures/datafiles/textures/motors/aerotech.png
    textures/datafiles/textures/motors/estes.jpg
    textures/datafiles/textures/motors/klima.jpg
    textures/datafiles/textures/motors/reusable.png
    textures/datafiles/textures/spiral-wound-alpha.png
    textures/datafiles/textures/wadding.png
    textures/datafiles/textures/wood.jpg
    "${PROJECT_SOURCE_DIR}/LICENSE"
    "${PROJECT_SOURCE_DIR}/NOTICE"
    "${PROJECT_SOURCE_DIR}/data/components/database/LICENSE"
    "${PROJECT_SOURCE_DIR}/data/fonts/dejavu/LICENSE"
    "${PROJECT_SOURCE_DIR}/data/fonts/dejavu/DejaVuSans.ttf"
    "${PROJECT_SOURCE_DIR}/data/fonts/dejavu/DejaVuSerif.ttf"
    "${PROJECT_SOURCE_DIR}/packaging/licenses/LGPL-3.0.txt"
    "${PROJECT_SOURCE_DIR}/packaging/licenses/QT-THIRD-PARTY-NOTICES.txt"
)
