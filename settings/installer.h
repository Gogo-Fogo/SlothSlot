#pragma once

typedef enum {
    INSTALL_READY,        // this build's patch is in place, nothing left over from AutoCart
    INSTALL_NEEDED,       // no patch yet
    INSTALL_UPGRADE,      // an earlier SlothSlot patch, or the old AutoCart module, to replace
    INSTALL_CONFLICT,     // someone else's HOME Menu patch is in the way, never touched
    INSTALL_UNSUPPORTED,  // this HOME Menu version or region has no patch yet
    INSTALL_STALE,        // SlothSlot files present, but the HOME Menu is no longer the supported one
    INSTALL_ERROR,
} InstallState;

InstallState checkInstall(void);
InstallState installSlothSlot(void);    // INSTALL_READY on success
InstallState uninstallSlothSlot(void);  // INSTALL_NEEDED on success
unsigned homeMenuVersion(void);         // installed version of the supported HOME Menu, 0 if absent
