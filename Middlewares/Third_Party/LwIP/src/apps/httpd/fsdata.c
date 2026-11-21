/*
 * Placeholder file added manually to work around a CubeMX 6.17 / F4 package
 * path mismatch.
 *
 * CubeMX's configuration (db/mcu/config/LWIP-STM32F4xx_Configs.xml) tells it
 * to copy "src/apps/httpd/fsdata.c" into generated projects, but STM32Cube
 * FW_F4 V1.28.3 ships the real lwIP file at "src/apps/http/fsdata.c".
 * Because the source path did not exist, CubeMX failed to copy it and left a
 * dangling reference in generated Keil projects; regenerating code also
 * removed any file placed in the project's apps/httpd folder.
 *
 * With this placeholder present, CubeMX can copy it successfully on every
 * code generation. It intentionally defines NO filesystem symbols, so it
 * never conflicts with a project's own filesystem data.
 *
 * Projects that use the lwIP httpd should provide their own filesystem data,
 * e.g. by defining HTTPD_USE_CUSTOM_FSDATA=1 and placing fsdata_custom.c in
 * an application directory that is on the include path (fs.c includes
 * HTTPD_FSDATA_FILE, so fsdata files must not be compiled separately).
 *
 * If the firmware package is upgraded, add this file again to the new
 * package's src/apps/httpd/ directory.
 */
typedef int fsdata_placeholder_t;
