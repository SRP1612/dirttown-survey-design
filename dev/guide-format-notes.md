# Guide PDF formatting follow-up

Resolved for the 1.1.0.0 draft. The owner’s 1.0.0.1 screenshot showed “p. 102” touching “Civil 3D integration”. The print layout now reserves 38 pt for the gutter and starts each page label 32 pt before the title. The rendered contents page was reviewed with all seven titles on one line. Civil 3D starts on page 97 in the 107-page export. Both bake menus fit on page 49 and the roadside comparison fits on page 51. The two wheel states, both loop states and both junction approaches each fit on a single page. All four world detail modes share one page. With the current font, “p. 102” leaves 6.5 pt before a title.

For later edits, regenerate with PyMuPDF and inspect the first page at actual size. Check three-digit labels and any title that wraps.
