// The public half of the key that signs updates: 128 hex digits, X then Y, on the curve P-256. It is not a secret.
// While it is empty, no update is ever accepted. The other half is held by molehome alone: see docs/RELEASING.md.
#pragma once
#define MOLECAM_UPDATE_KEY "1c1ff4e27f9823cdf33c5573d4c1c3c4d25b83c4637059ca3499b1416efebb0f2222dd60e662595f9d9dedd1011c02e0703a37a0751ff71ee3f4a96c9ab88247"
