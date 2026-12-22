# Nexus publication checks

Use the [release handbook](../../../../dev/RELEASING.md#publish-verify-and-announce)
and the current candidate's approved destinations. Run commands from the checkout root.

## Reconcile the live release

- Check the remote tag's commit, GitHub release and assets before resuming an
  interrupted publish. Preserve the reviewed ZIPs. Check `python -I dev/nexus.py files`
  and `python -I dev/nexus.py diff` against the packet. Reuse the existing file IDs
  for the two main and two optional downloads. Leave staging3 alone.
- Check the live version, changelog, edition descriptions and actual loader version
  for Complete and Plugin. Verify Pages serves the release commit's landing page,
  HTML guide, linked images, posters and clips. Check the offline PDF inside the
  applicable ZIPs. Only expect a public PDF when the site actually links one.

## Change the gallery when authorized

1. The release API updates the listing and files. Use the signed-in mod editor's
   Media section for images. Refresh after the API update. Back up the current
   primary image, gallery originals, IDs, captions and order privately. Preserve
   the previous header before replacing it. Check which images the description uses.
2. Match the numbered upload folder to the reviewed gallery plan. Keep the header
   and main image copies out of the batch. Windows may truncate long quoted
   filename lists. Use smaller batches and check what arrived before retrying.
3. Media actions can persist while the page Save button stays disabled. After
   an interruption, read the live gallery and editor before repeating any action.
   Use short computer-use calls with a fresh observation after each change.
   Match uploaded images by content and permanent URL or ID. Concurrent uploads
   can land out of order, and Nexus can recompress them. A reduced-size visual
   comparison helps match files when hashes differ.
4. Select the intended gallery image as thumbnail. Nexus may move it to the front.
   Replace the header separately and confirm the crop. Save each title against
   its matched image. Prefer **Hide from gallery** for superseded author images.
   Leave user submissions and their settings alone. If drag ordering fails,
   **Show in gallery** can append a hidden image. Verify the resulting order.
5. Reload and check the public banner, thumbnail, count, captions, comparisons
   and inline media. The API's `primary_image` can also occur in `gallery_images`.
   Count unique gallery entries and verify the banner on the page itself.

## Verify player downloads

- Use `dev/nexus.py` helpers `find_mod` and `file_versions` to check each target's
  version, category, `game_scoped_id` and `security_scan_status`. A page-wide
  warning can coexist with cleared current files. Inspect historical versions,
  disclose unresolved warnings and leave older quarantined files untouched.
- Once the target scans clear, download each actual ZIP. If API download links
  return 403, use the authorized signed-in website's **Manual download** flow.
  Choose the exact version row. Optional files can show a requirements dialog.
  Follow the selected file's download and check its edition and website file ID.
  Wait for completed files in Downloads.
- Compare each downloaded SHA-256 with the corresponding reviewed entry in
  `dist/release-V/SHA256SUMS` and test ZIP integrity. Nexus renames files.
  Match by edition and verified content. Metadata or a scan link alone cannot
  establish what downloaded. On mismatch, stop verification and announcement.
  Keep the download evidence private and run `release.bat verify` on the clean tag.
- After `release.bat verify` succeeds, record the four hashes. The reviewed ZIPs in `dist/`
  are the copy to keep, so do not archive a second Nexus set. `release.bat tidy --delete`
  removes the matching browser downloads. It keeps any file whose hash differs.
