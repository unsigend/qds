# Sphinx configuration for qds.

project = "qds"
author = "Yixiang Qiu"
copyright = "2026 - 2027, Yixiang Qiu"

import os
import re

def _version():
    path = os.path.join(os.path.dirname(__file__), "..", "mk", "config.mk")
    text = open(path, encoding="utf-8").read()
    get = lambda k: re.search(r"^%s\s*=\s*(\d+)" % k, text, re.M).group(1)
    return ".".join(get("VERSION_" + k) for k in ("MAJOR", "MINOR", "PATCH"))

release = version = _version()

extensions = []

primary_domain = "c"
highlight_language = "c"
maximum_signature_line_length = 80
toc_object_entries_show_parents = "hide"
add_function_parentheses = False

html_theme = "furo"
html_title = "qds"
html_static_path = ["_static"]
html_css_files = [
    "https://fonts.googleapis.com/css2?family=Inter:opsz,wght@14..32,400..700"
    "&family=Fira+Code:wght@400..600&display=swap",
    "qds.css",
]
html_show_sphinx = False
html_copy_source = False
html_show_sourcelink = False
pygments_style = "friendly"
pygments_dark_style = "github-dark"

_mono = '"Fira Code", ui-monospace, SFMono-Regular, Menlo, monospace'
_sans = 'Inter, ui-sans-serif, system-ui, -apple-system, "Segoe UI", sans-serif'

_github = "https://github.com/unsigend/qds"

html_theme_options = {
    "source_repository": _github + "/",
    "source_branch": "main",
    "source_directory": "docs/",
    "top_of_page_buttons": [],
    "footer_icons": [
        {
            "name": "GitHub",
            "url": _github,
            "html": (
                '<svg stroke="currentColor" fill="currentColor" stroke-width="0" '
                'viewBox="0 0 16 16"><path fill-rule="evenodd" d="M8 0C3.58 0 0 '
                "3.58 0 8c0 3.54 2.29 6.53 5.47 7.59.4.07.55-.17.55-.38 "
                "0-.19-.01-.82-.01-1.49-2.01.37-2.53-.49-2.69-.94-.09-.23-.48-.94"
                "-.82-1.13-.28-.15-.68-.52-.01-.53.63-.01 1.08.58 1.23.82.72 1.21 "
                "1.87.87 2.33.66.07-.52.28-.87.51-1.07-1.78-.2-3.64-.89-3.64-3.95 "
                "0-.87.31-1.59.82-2.15-.08-.2-.36-1.02.08-2.12 0 0 .67-.21 2.2.82"
                ".64-.18 1.32-.27 2-.27.68 0 1.36.09 2 .27 1.53-1.04 2.2-.82 "
                "2.2-.82.44 1.1.16 1.92.08 2.12.51.56.82 1.27.82 2.15 0 3.07-1.87 "
                "3.75-3.65 3.95.29.25.54.73.54 1.48 0 1.07-.01 1.93-.01 2.2 0 .21"
                '.15.46.55.38A8.013 8.013 0 0016 8c0-4.42-3.58-8-8-8z"></path></svg>'
            ),
            "class": "",
        },
    ],
    "light_logo": "logo-light.png",
    "dark_logo": "logo-dark.png",
    "sidebar_hide_name": True,
    "navigation_with_keys": True,
    "light_css_variables": {
        "font-stack": _sans,
        "font-stack--monospace": _mono,
        "font-stack--headings": _sans,
        "color-code-background": "#f6f8fa",
        "color-inline-code-background": "#f1f3f5",
        "color-brand-primary": "#2563eb",
        "color-brand-content": "#2563eb",
        "color-brand-visited": "#2563eb",
    },
    "dark_css_variables": {
        "color-code-background": "#1c1f24",
        "color-inline-code-background": "#24272d",
        "color-brand-primary": "#6b9bff",
        "color-brand-content": "#6b9bff",
        "color-brand-visited": "#6b9bff",
    },
}
