- **Right pictures on graphics units that work in groups of four.** The Vulkan
  engines for local pictures (`sd-server`, for Linux and Windows, x64 and ARM)
  are built again with two fixes of our own. Without them such a device could
  give vertical stripes or wrong colours. Few have such groups: Mesa's
  software device on ARM does, and some older Mali chips may. Who has one of
  these engines is offered it once more (20 to 30 MB); the models stay.
