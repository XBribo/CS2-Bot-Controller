#pragma once
#include <ISmmAPI.h>
#include <cstddef>

class ISchemaSystem;
class ISource2Server;
extern ISchemaSystem* g_schemaSystem;

namespace cs2bc::interfaces {
extern ISource2Server* g_server;

// Resolves engine interfaces and optional voice support.
bool Init(SourceMM::ISmmAPI* ismm, char* error, size_t maxlen);
// Clears consumers of the borrowed engine interfaces.
void Reset();
} // namespace cs2bc::interfaces
