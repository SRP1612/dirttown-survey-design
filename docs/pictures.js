// Keep each screenshot set local to the walkthrough that opened it.
function bindPictures(dialog, selector, groupFor, show) {
  if (!dialog.showModal) return;
  const back = dialog.querySelector('[data-back]');
  const next = dialog.querySelector('[data-forward]');
  const position = dialog.querySelector('[data-position]');
  const groups = new Map();
  let pictures, index;
  function display(i) {
    index = (i + pictures.length) % pictures.length;
    const single = pictures.length === 1;
    back.hidden = next.hidden = position.hidden = single;
    position.textContent = (index + 1) + ' / ' + pictures.length;
    show(pictures[index]);
  }
  document.querySelectorAll(selector).forEach(link => {
    const group = groupFor(link);
    if (!groups.has(group)) groups.set(group, []);
    const set = groups.get(group);
    const start = set.push(link) - 1;
    link.addEventListener('click', event => {
      if (event.ctrlKey || event.metaKey || event.shiftKey || event.altKey) return;
      event.preventDefault();
      pictures = set;
      display(start);
      dialog.showModal();
    });
  });
  back.onclick = () => display(index - 1);
  next.onclick = () => display(index + 1);
  dialog.addEventListener('keydown', event => {
    if (pictures.length < 2 || event.altKey || event.ctrlKey || event.metaKey ||
        dialog.querySelector('.zoomed')) return;
    if (event.key === 'ArrowLeft' || event.key === 'ArrowRight') {
      event.preventDefault();
      display(index + (event.key === 'ArrowRight' ? 1 : -1));
    }
  });
}
