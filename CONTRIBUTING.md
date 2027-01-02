# Documentation source

This orphan branch publishes the combined PinBridge and PyPinBridge documentation using the GitHub Pages Jekyll build. The implementation repositories' main branches remain the authoritative source of code and engineering references.

## Editing

- Write pages in Markdown. Use YAML front matter with title, permalink and section; the default layout comes from _config.yml.
- Keep permalinks stable. Add new chapters to _data/navigation.yml in reading order; the sidebar and previous/next links are generated from this file.
- Link between site pages with the Jekyll relative_url filter so links work beneath /PinBridge. Use absolute links for external engineering references.
- Use second-level headings for the automatic on-page contents, fenced code blocks with language identifiers, and ordinary Markdown tables.
- Update the version context in _config.yml and the compatibility chapter when qualification changes. Keep planned entries clearly marked until populated.

## Diagrams

The introductory diagrams are static vector images generated from Graphviz DOT source in assets/diagrams. They are served locally, require no remote scripts, and remain legible when printed. Regenerate an edited diagram with Graphviz, for example:

```sh
dot -Tsvg assets/diagrams/system-overview.dot -o assets/diagrams/system-overview.svg
```

Add meaningful alternative text in the Markdown page. Keep diagrams and their sources together.

## Preview

GitHub Pages builds the gh-pages branch with Jekyll. To preview locally, use a supported Ruby/Bundler environment with the GitHub Pages gem installed and run `jekyll serve --baseurl /PinBridge` from this branch; then open the local /PinBridge/ URL printed by Jekyll. On Windows a Linux/WSL environment can be used for the Jekyll toolchain.

The published site is at https://topquark22.github.io/PinBridge/.
