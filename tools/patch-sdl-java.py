"""SDL's hidden Android text box asks the keyboard for predictions and
autocorrect; AmiWave's search and name boxes want neither (Samsung's keyboard
rewrote what was typed, the first time above all). Patches SDLActivity.java."""
import re
import sys

p = sys.argv[1]
s = open(p).read()
new, n = re.subn(r"outAttrs\.inputType\s*=\s*InputType\.TYPE_CLASS_TEXT\s*\|\s*InputType\.TYPE_TEXT_FLAG_MULTI_LINE\s*;",
                 "outAttrs.inputType = InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS | "
                 "InputType.TYPE_TEXT_VARIATION_VISIBLE_PASSWORD;", s)
if n != 1:
    sys.exit("patch-sdl-java: SDL's inputType line not found")
open(p, "w").write(new)
print("patch-sdl-java: no predictions in the text box")
