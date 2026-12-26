// The public half of the key that signs updates: 128 hex digits, X then Y, on the curve P-256. It is not a secret.
// While it is empty, no update is ever accepted. The other half is held by molehome alone: see docs/RELEASING.md.
#pragma once
#define MOLECAM_UPDATE_KEY ""
