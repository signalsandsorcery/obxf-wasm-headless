/*
 * Minimal headless MTS-ESP stub for OB-Xf WebAssembly builds (GPL-3.0-or-later).
 * Keeps Tuning in 12-TET / fixed retuning mode without native dlopen dependencies.
 */
#ifndef OBXF_WASM_COMPAT_LIBMTSCLIENT_H
#define OBXF_WASM_COMPAT_LIBMTSCLIENT_H

struct MTSClient;

inline MTSClient *MTS_RegisterClient() { return nullptr; }
inline void MTS_DeregisterClient(MTSClient *) {}
inline bool MTS_HasMaster(MTSClient *) { return false; }
inline double MTS_RetuningInSemitones(MTSClient *, char, char) { return 0.0; }
inline const char *MTS_GetScaleName(MTSClient *) { return "12-TET"; }

#endif // OBXF_WASM_COMPAT_LIBMTSCLIENT_H
