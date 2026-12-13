#pragma once
// SlothSlot version and the HOME Menu builds the patch supports.
#define SLOTHSLOT_VERSION_STRING "1.0.1"

// The patch is built for one HOME Menu binary. Luma applies code.ips without any check,
// so the app must never install it onto another version or region.
#define SLOTHSLOT_HOME_TITLE 0x0004003000008F02ULL  /* USA HOME Menu */
#define SLOTHSLOT_HOME_VERSION 30720               /* 11.17 */
#define SLOTHSLOT_HOME_REGION "USA"
#define SLOTHSLOT_PATCH_DIR "/luma/titles/0004003000008F02"
#define SLOTHSLOT_PATCH_PATH SLOTHSLOT_PATCH_DIR "/code.ips"
