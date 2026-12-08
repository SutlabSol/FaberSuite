/*
CONFLUENCE_PRE.H

Pre-engine SDL3 Launchpad for zero-data first launch in OpenCE Confluence.
Displays the 3-card OpenCE Confluence Launchpad (Halo: CE, Halo SPV3,
Stubbs the Zombie) and handles Halo Xbox .ISO extraction + SPV3 install linking
before launching into the full engine.
*/

#ifndef CONFLUENCE_PRE_H
#define CONFLUENCE_PRE_H

/* Returns: 1 = data ready to launch, 0 = user quit, -1 = fallback to dialog. */
int confluence_pre_run(const char *destination);

#endif
