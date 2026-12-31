#pragma once
#include <stdbool.h>

typedef enum {
    INSTALL_READY,        // this build's patch is in place (alone or merged), nothing left over from AutoCart
    INSTALL_NEEDED,       // no patch yet
    INSTALL_MERGE,        // another non-overlapping HOME Menu patch is installed; SlothSlot can run alongside it
    INSTALL_UPGRADE,      // an earlier SlothSlot patch, or the old AutoCart module, to replace
    INSTALL_CONFLICT,     // another HOME Menu patch uses the same bytes or isn't valid IPS, never touched
    INSTALL_UNSUPPORTED,  // this HOME Menu version or region has no patch yet
    INSTALL_STALE,        // SlothSlot files present, but the HOME Menu is no longer the supported one
    INSTALL_ERROR,
} InstallState;

InstallState checkInstall(void);
InstallState installSlothSlot(void);    // INSTALL_READY on success
InstallState uninstallSlothSlot(void);  // INSTALL_NEEDED on success
bool installerHasOtherPatch(void);      // true when the installed patch also carries another HOME Menu patch
unsigned homeMenuVersion(void);         // installed version of the supported HOME Menu, 0 if absent
