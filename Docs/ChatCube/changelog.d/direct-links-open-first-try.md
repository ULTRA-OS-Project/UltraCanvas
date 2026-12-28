- **Fixed:** a direct connection between two devices sometimes did not open
  although both were there, and was then left alone for a minute - most often
  with a device that had just been linked or had just come online. ChatCube
  waited for an answer to an offer that had never arrived, and turned down
  the other device's own. Messages went through the relay meanwhile, so none
  was lost. The connection now opens as soon as both devices are there, also
  when both begin one at the same moment. With a ChatCube from before this on
  the other side it can still happen.
