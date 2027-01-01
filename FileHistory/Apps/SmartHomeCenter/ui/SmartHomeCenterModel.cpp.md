# Apps/SmartHomeCenter/ui/SmartHomeCenterModel.cpp

- **0.5.2** a door lock reads "Locked" from a text of its own (lock), not the standard set's (de "Gesperrt")
- **0.5.1** a smoke or CO sensor at rest reads "Clear" as a state (sensor), a lock's kind is "Door lock": the standard set's "Clear" and "Lock" are verbs (de "Leeren", "Sperren")
- **0.5.0** ReadTypedNumber, for the fields a person types a number into
- **0.4.0** a reading not reported yet shows "—" (thermostat, blind, climate sensor), and is left out of the inside temperature
- **0.3.0** its words through Tr; the event keys stay English (they are compared, not read)
- **0.2.0** rooms in the home model's order
