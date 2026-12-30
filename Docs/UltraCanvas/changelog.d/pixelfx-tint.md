- **`PixelFX::Colour::Tint(image, colour, strength)`** gives a picture the hue of
  one colour and keeps the lightness of every pixel (Rec. 601 luma, as the
  histogram's Luminosity counts it) and its alpha. Strength 1 leaves shades of
  that colour, less a cast over the picture's own colours. UltraPaint's *Adjust >
  Tint* is built on it.
