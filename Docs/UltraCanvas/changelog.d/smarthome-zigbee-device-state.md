- **SmartHome: Zigbee devices keep their state.** A ZCL attribute cache with
  reporting configured at interview (and IAS zones enrolled), device objects
  for lights, switches, blinds, thermostats, locks and sensors, and the node
  table saved per network (`zigbee-<extended PAN>.json`) and read back.
- **Zigbee: install codes.** `CommissionWithCode` / `CommissionWithQR` take
  `Z:<EUI-64>$I:<code>` or the two written out, check the code's
  CRC-16/X-25, derive the link key (Matyas-Meyer-Oseas hash, checked against
  Silicon Labs' published vector) and open the network.
- **Zigbee: scenes are stored on the devices.** `AddScene` / `RemoveScene`
  send Add Scene and Remove Scene to the group instead of only noting them.
- **Zigbee: the mesh's real shape.** `RefreshTopology` reads the
  coordinator's neighbour and route tables and every router's (Mgmt_Lqi,
  Mgmt_Rtg, page by page); `GetNeighbors`, `GetRoutes` and `GetTopology` give
  each node its parent, depth, neighbours and link quality.
- **SmartHome: `SmartHomeZigbeeNcpTest`** runs the backend against a fake
  EZSP stick on a pseudo terminal.
