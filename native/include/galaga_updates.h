#ifndef GALAGA_UPDATES_H
#define GALAGA_UPDATES_H
#define GALAGA_RELEASES_URL "https://github.com/Unborne-Fetus/Galaga/releases"
#define GALAGA_RELEASES_PATH "/repos/Unborne-Fetus/Galaga/releases?per_page=30"
#define GALAGA_TAG_CAP 80
enum GalagaUpdate { UPDATE_IDLE, UPDATE_CHECKING, UPDATE_CURRENT, UPDATE_AVAILABLE, UPDATE_NONE, UPDATE_ERROR, UPDATE_DOWNLOADING, UPDATE_READY, UPDATE_INSTALL_ERROR };
enum GalagaUpdate galaga_resolve_release(const char *,const char *,char tag[GALAGA_TAG_CAP]);
void galaga_update_start(void);
enum GalagaUpdate galaga_update_status(void);
const char *galaga_update_tag(void);
#ifdef _WIN32
void galaga_update_download(void);
int galaga_update_install(void);
int galaga_windows_stage(const char *);
int galaga_windows_apply(void);
void galaga_windows_discard(void);
#endif
#endif
