# Nexus publication checks

Use the [release handbook](../../../../dev/RELEASING.md#publish-verify-and-announce)
and the current candidate's approved destinations. Run commands from the checkout root.

## Reconcile the live release

- Check the remote tag's commit, GitHub release and assets before resuming an
  interrupted publish. Preserve the reviewed ZIPs. Check `python -I dev/nexus.py files`
  and `python -I dev/nexus.py diff` against the packet. Reuse the existing file IDs.
  Expect two main and three optional downloads. On the first Nexus release after 1.1.0.0,
  create the optional **Survey Design Simplified Chinese Guide** once, with mod manager
  downloads off. Pin its `file_id` in place of `create_after` when recording the verified
  baseline. Leave staging3 alone.
- Check the live version, changelog, edition descriptions and actual loader version
  for Complete and Plugin. Verify Pages serves the release commit's landing page,
  HTML guide, linked images, posters and clips. Check the offline PDF inside the
  applicable ZIPs. Only expect a public PDF when the site actually links one.

## Change the gallery when authorized

**Express exception.** Before any edits, record the public header and main
image IDs or URLs. Keep both unchanged. Skip the replacement step below and
preserve any primary image shared with the gallery or thumbnail. Verify both
after saving. If a gallery action would replace either image, leave that action
pending and report it.

1. The release API updates the listing and files. Use the signed-in mod editor's
   Media section for images. Refresh after the API update. Compare the approved
   preview with live IDs, captions and order. Reuse the prior local originals and
   receipts. Preserve missing originals before replacing them. Change only the
   affected slots and check which images the description uses.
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
   Outside Express, replace the header separately when requested and confirm the crop. Save each title against
   its matched image. Prefer **Hide from gallery** for superseded author images.
   Leave user submissions and their settings alone. If drag ordering fails,
   **Show in gallery** can append a hidden image. Verify the resulting order.
5. Reload and check the public banner, thumbnail, count, captions, comparisons
   and inline media. The API's `primary_image` can also occur in `gallery_images`.
   Count unique gallery entries and verify the banner on the page itself.

## Verify the live release

1. Use the signed-off ZIPs in `dist/` for upload. Keep the upload results with the
   release packet. Trust the recorded previous baseline. Do not download old files
   or fetch the new ZIPs just to compare them with the ones just uploaded.
2. Run `release.bat verify` on the clean tag. It compares GitHub asset digests.
   With a Nexus key it reads the active file slots, current versions, categories,
   website IDs and scan reports. Check all five current files are available, the
   correct editions, and cleared by Nexus. Confirm missing details on the public
   Files page. Without a key check the same items on the website. Keep staging3
   separate. A page-wide warning may refer to an older file. Leave quarantined
   files alone and report unresolved warnings.
3. Confirm the changelog, installation advice, links, thumbnail, header, captions,
   gallery and inline pictures match the approved draft. Withhold confirmation
   and announcement on incomplete scans, wrong slots or unexplained differences.
   The receipt records listing checks separately from the local and GitHub hashes.
4. Investigate a suspect upload, player report or requested byte audit individually.
   After scan clearance, compare only the affected download with its reviewed
   SHA-256 and test ZIP integrity. Keep the result privately. A confirmed mismatch
   blocks verification. Never claim a downloaded hash match from metadata alone.
