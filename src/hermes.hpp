#pragma once
#include "providers.hpp"
#include "hermes_data.hpp"
#include "client.hpp"

namespace hermes {

inline string profile;
inline bool setup = false;
string activeProfile();
vector<string> profiles();
string executable(bool github=false);
vector<J> sessions();
void spawn(VteTerminal *term, const string &id);

} // namespace hermes
