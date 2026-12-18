#pragma once
#include "hermes_data.hpp"
#include "client.hpp"

namespace hermes {
inline bool selected = false;
inline string profile;
inline bool setup = false;
string activeProfile();
vector<string> profiles();
string executable();
vector<J> sessions();
void spawn(VteTerminal *term, const string &id);

} // namespace hermes
