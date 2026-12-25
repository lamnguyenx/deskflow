/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2011 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "server/ClientProxy1_4.h"

#include "base/IEventQueue.h"
#include "base/Log.h"
#include "deskflow/ProtocolTypes.h"
#include "deskflow/ProtocolUtil.h"
#include "server/Server.h"

#include <cstring>

//
// ClientProxy1_4
//

ClientProxy1_4::ClientProxy1_4(const std::string &name, deskflow::IStream *stream, Server *server, IEventQueue *events)
    : ClientProxy1_3(name, stream, events),
      m_server(server)
{
  assert(m_server != nullptr);
}

bool ClientProxy1_4::parseMessage(const uint8_t *code)
{
  if (memcmp(code, kMsgCSwitchToPrimarySlot, 4) == 0) {
    int32_t slot = 0;
    if (!ProtocolUtil::readf(getStream(), kMsgCSwitchToPrimarySlot + 4, &slot)) {
      return false;
    }
    LOG_DEBUG("client \"%s\" requested switch to primary display %d", getName().c_str(), static_cast<int>(slot));
    getServer()->switchToPrimary(static_cast<int>(slot));
    return true;
  }

  if (memcmp(code, kMsgCSwitchToPrimary, 4) == 0) {
    LOG_DEBUG("client \"%s\" requested switch to primary", getName().c_str());
    getServer()->switchToPrimary();
    return true;
  }

  return ClientProxy1_3::parseMessage(code);
}
