- **UltraAI makes pictures on this computer, with nothing to install by hand.**
  The Image Generation window asks once, downloads FLUX.2 klein 4B (5.3 GB,
  Apache-2.0) and its engine, stable-diffusion.cpp's `sd-server`, and makes the
  picture there; nothing typed leaves the computer. Without a graphics card a
  picture of 512 x 512 takes under two minutes on four processor cores.
- **The Image Generation window is new.** It shows the picture, and a rough one
  after every step while it is made; it changes a picture you open, or the one
  just made, as you describe ("make it winter"); it goes back and forth through
  the pictures made, saves in every picture format of the save dialog, and
  works with the cloud services and ComfyUI as before. `UltraAIApp --images`
  opens it.
- **Pictures are marked as made or changed by AI**, for programs to read (XMP,
  IPTC `DigitalSourceType`), with the model's name and without the prompt. The
  mark stays when the window saves as PNG, JPEG, WebP, AVIF or TIFF.
- A file two local models share is downloaded once: with Qwen3 4B installed,
  the picture model is 2.9 GB. The Local models page says so.
- A model download that loses its connection goes on by itself where it
  stopped. Only the third failure in a row stops it.
- The window that offers a model download no longer cuts off its buttons, and
  says why a download failed.
- For developers: `IImageGen` on the `local` provider (create, edit, inpaint,
  reference pictures, progress, cancel), the `stable-diffusion-cpp` provider
  for an `sd-server` of your own, and `LocalModelFile::role` for models of
  several parts.
