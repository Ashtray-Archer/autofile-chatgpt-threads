#ifndef AF_FILING_SNAPSHOT_H
#define AF_FILING_SNAPSHOT_H
#include <stdio.h>
#include "autofile_api.h"
/* Serialize metadata only. Caller supplies trusted account-bound GET transport.
 * Caller must discard output unless AF_OK and final complete marker are present. */
af_status af_filing_snapshot(const af_client *client, const char *kind,
                             const char *const *ids, size_t count, FILE *out);
#endif
