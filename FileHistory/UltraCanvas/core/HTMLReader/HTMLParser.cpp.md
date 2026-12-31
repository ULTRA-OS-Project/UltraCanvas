# UltraCanvas/core/HTMLReader/HTMLParser.cpp

- **1.7.0** (2026-12-12) text nodes and elements record where they were read (Node::sourceStart / sourceEnd)
- **1.6.0** ParseOptions::cdataAsText: a CDATA section is the text of its element (a news feed's <title><![CDATA[...]]>), not dropped
- **1.5.1** the SVG / MathML name tables are built once, thread-safely: parsing on several threads at once crashed in the hash table
- **1.5.0** elements nest at most kMaxTreeDepth deep; deeper ones are leaves
- **1.4.0** the newline right after a <pre>, <listing> or <textarea> start tag is not content, as in HTML's tree builder
- **1.3.0** foreign content: inside <svg> / <math> the SVG and MathML names keep their case (the standard's adjustment tables), HTML resumes at foreignObject / desc / title / annotation-xml / mi...
- **1.2.0** <!DOCTYPE> recorded; quirks mode decided from it
- **1.1.0** <style media="..."> becomes an @media block
