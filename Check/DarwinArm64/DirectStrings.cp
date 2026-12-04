MODULE DirectStrings;
CONST greeting = "hello";
TYPE Wide = ARRAY 16 OF CHAR; Narrow = ARRAY 16 OF SHORTCHAR;
VAR a: ARRAY 16 OF SHORTCHAR; b: ARRAY 16 OF CHAR; exact: ARRAY 6 OF SHORTCHAR;
PROCEDURE Test(IN text: ARRAY OF SHORTCHAR): BOOLEAN;
BEGIN RETURN (LEN(text) = 6) & (text = "hello") END Test;
PROCEDURE ChangeValue(text: ARRAY OF CHAR): BOOLEAN;
BEGIN text[0]:="j"; RETURN text="jello" END ChangeValue;
PROCEDURE FixedWide(text: Wide): BOOLEAN;
BEGIN
 ASSERT((text="hello")&(text[15]=0X)); text[0]:="j"; RETURN text="jello"
END FixedWide;
PROCEDURE FixedNarrow(text: Narrow): BOOLEAN;
BEGIN
 ASSERT((text="hello")&(text[15]=0X)); text[0]:="j"; RETURN text="jello"
END FixedNarrow;
PROCEDURE FixedUnicode(text: Wide): BOOLEAN;
BEGIN RETURN (text="árvíz")&(text[15]=0X) END FixedUnicode;
PROCEDURE FixedIn(IN text: Narrow): BOOLEAN;
BEGIN RETURN (text="hello")&(text[15]=0X) END FixedIn;
PROCEDURE Main*(): INTEGER;
BEGIN
 ASSERT(FixedIn("hello")); a:="hello"; ASSERT(CAP(a[0])="H");
 ASSERT(FixedWide("hello")); ASSERT(FixedNarrow("hello")); ASSERT(FixedUnicode("árvíz"));
 a := greeting; b := "hello"; exact := greeting; ASSERT(exact = a);
 ASSERT(Test("hello")); ASSERT(ChangeValue("hello")); ASSERT(ChangeValue(b)); ASSERT(b="hello"); ASSERT(a = b); ASSERT(a = "hello"); ASSERT(b # "hell");
 ASSERT(a < "world"); ASSERT(b > "hell");
 b := "水"; ASSERT(b = "水"); ASSERT(b > a);
 b := ""; ASSERT(b = ""); ASSERT(b < a);
 b := "árvíz"; ASSERT(b = "árvíz"); b := a$; ASSERT(b = a);
 ASSERT(a[5] = 0X); ASSERT(b[5] = 0X);
 ASSERT(LEN(a$) = 5); ASSERT(LEN(b$) = 5);
 b := ""; ASSERT(LEN(b$) = 0);
 RETURN 37
END Main;
END DirectStrings.
