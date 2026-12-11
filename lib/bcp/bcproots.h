// Root CAs trusted for the BCP API
// (c) 2025 Honza Skýpala
// WTFPL license applies

#ifndef BCPROOTS_H
#define BCPROOTS_H

// Concatenated PEM certificates for WiFiClientSecure::setCACert()
extern const char BCP_ROOT_CAS_PEM[];

#ifdef BCP_DEV
// A root CA the BCP certificate does not chain to, for testing that verification rejects it
extern const char BCP_WRONG_ROOT_CA_PEM[];
#endif

#endif
