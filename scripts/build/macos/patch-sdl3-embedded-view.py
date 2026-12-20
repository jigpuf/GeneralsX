#!/usr/bin/env python3
"""Keep an external Cocoa NSView in place when SDL wraps it.

SDL 3.4.2 calls [NSWindow setContentView:] for every window, including a Qt
child view passed through SDL_PROP_WINDOW_CREATE_COCOA_VIEW_POINTER. That
replaces the editor window's content view. The Metal view is also parented to
the window content view and sized with that view's frame.

Game windows are created by SDL itself and are not SDL_WINDOW_EXTERNAL, so
their content-view setup stays the same. The Metal view still parents to
sdlContentView, which for those windows is the content view.
"""

import pathlib
import sys

MARKER = "GeneralsX embedded Cocoa view"


def patch_file(path: pathlib.Path, replacements: list[tuple[str, str]]) -> None:
    text = path.read_text(encoding="utf-8")
    if MARKER in text:
        print(f"already patched {path}")
        return
    for old, new in replacements:
        if old not in text:
            raise SystemExit(f"pattern not found in {path}:\n{old}")
        text = text.replace(old, new, 1)
    path.write_text(text, encoding="utf-8")
    print(f"patched {path}")


def main() -> None:
    if len(sys.argv) != 2:
        raise SystemExit("usage: patch-sdl3-embedded-view.py <sdl3-source-dir>")
    root = pathlib.Path(sys.argv[1])
    window = root / "src/video/cocoa/SDL_cocoawindow.m"
    metal = root / "src/video/cocoa/SDL_cocoametalview.m"
    if not window.is_file() or not metal.is_file():
        raise SystemExit(f"SDL Cocoa sources not found under {root}")

    patch_file(
        window,
        [
            (
                "        [nswindow setContentView:nsview];\n",
                "        // GeneralsX embedded Cocoa view: a Qt child NSView must stay a subview.\n"
                "        if (!(window->flags & SDL_WINDOW_EXTERNAL) || [nswindow contentView] == nsview) {\n"
                "            [nswindow setContentView:nsview];\n"
                "        }\n",
            )
        ],
    )
    patch_file(
        metal,
        [
            (
                "        NSView *view = data.nswindow.contentView;\n",
                "        // GeneralsX embedded Cocoa view: draw into the wrapped view, not the Qt root.\n"
                "        NSView *view = data.sdlContentView ? data.sdlContentView : data.nswindow.contentView;\n",
            ),
            (
                "        newview = [[SDL3_cocoametalview alloc] initWithFrame:view.frame\n",
                "        NSRect metalFrame = (window->flags & SDL_WINDOW_EXTERNAL) ? view.bounds : view.frame;\n"
                "        newview = [[SDL3_cocoametalview alloc] initWithFrame:metalFrame\n",
            ),
        ],
    )


if __name__ == "__main__":
    main()
