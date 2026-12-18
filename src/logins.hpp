#pragma once
#include "protocol.hpp"
#include "unread.hpp"

namespace logins {
using Json = nlohmann::json;
inline bool matches(const Json &row, const std::string &address,
                    const std::string &user) {
  return row.value("url", "") == address && row.value("username", "") == user;
}
inline Json list(const Json &config) {
  auto rows = config.value("saved_logins", Json::array());
  if (!config.value("auth_token", "").empty()) {
    Json current = Json::object();
    for (auto field :
         {"url", "username", "auth_token", "project", "api_key", unread::key})
      if (config.contains(field))
        current[field] = config.at(field);
    rows.insert(rows.begin(), current);
  }
  return rows;
}
inline Json activate(const Json &config, const std::string &address,
                     const std::string &user, const std::string &token) {
  auto next = cloudcli::signedOutConfig(config);
  auto saved = Json::array();
  for (auto &row : list(config)) {
    if (matches(row, address, user)) {
      for (auto key : {"project", "api_key", unread::key})
        if (row.contains(key))
          next[key] = row[key];
    } else
      saved.push_back(row);
  }
  if (!saved.empty())
    next["saved_logins"] = saved;
  next["url"] = address;
  next["username"] = user;
  next["auth_token"] = token;
  if (!next.contains("project"))
    next["project"] = cloudcli::loginDirectory(config, address, user);
  return next;
}
inline Json signOut(const Json &config) {
  auto next = cloudcli::signedOutConfig(config);
  if (config.contains("saved_logins"))
    next["saved_logins"] = config.at("saved_logins");
  return next;
}
} // namespace logins
