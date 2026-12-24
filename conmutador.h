#ifndef CONMUTADOR_H
#define CONMUTADOR_H

#include "ns3/bridge-net-device.h"
#include "ns3/net-device-container.h"
#include "ns3/node-container.h"
#include "ns3/node.h"
#include "ns3/object-factory.h"

using namespace ns3;

class Conmutador : public Node
{
public:
    static TypeId GetTypeId();
    Conmutador();
    NetDeviceContainer Add(NodeContainer nodos);

private:
    ObjectFactory m_deviceFactory;
    Ptr<BridgeNetDevice> gestor;
};

#endif
