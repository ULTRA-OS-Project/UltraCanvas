# UltraCanvas/include/HTMLReader/HTMLParser.h

- **1.5.0** (2026-12-12) every node read from the text knows where (Node::sourceStart / sourceEnd)
- **1.4.1** the head says CDATA's text is dropped unless cdataAsText
- **1.4.0** ParseOptions::cdataAsText: CDATA sections kept as text (feeds, XML)
- **1.3.0** kMaxTreeDepth: elements nest at most 128 deep
- **1.2.0** foreign content: inside <svg> and <math>, tag and attribute names take the case their vocabulary defines (linearGradient, viewBox), as the HTML standard adjusts them
- **1.1.0** records the doctype (Document::doctype / quirksMode)
