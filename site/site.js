// The model of the app's window: choosing a tab group shows its place and its tabs.
const demo = document.getElementById('demo');
const element = (tag, text) => Object.assign(document.createElement(tag), { textContent: text });
const tabGroups = demo.querySelectorAll('button');
for (const button of tabGroups) {
  button.style.setProperty('--c', button.dataset.c);
  button.addEventListener('click', () => {
    for (const other of tabGroups) other.setAttribute('aria-pressed', String(other === button));
    demo.querySelector('.view').style.setProperty('--c', button.dataset.c);
    document.getElementById('crumbs').replaceChildren(
      ...button.dataset.path.split('|').map(name => element('span', name)),
      element('b', button.textContent));
    document.getElementById('tabs').replaceChildren(
      ...button.dataset.tabs.split('|').map(title => element('li', title)));
  });
}

// Put the visitor's system first among the downloads.
const names = { win: 'Windows', mac: 'macOS', linux: 'Ubuntu' };
const downloads = document.getElementById('downloads');
const agent = navigator.userAgent;
const mobile = /Android|iPhone|iPad/.test(agent);
const system = mobile ? 'win' : /Mac/.test(agent) ? 'mac' : /Linux/.test(agent) ? 'linux' : 'win';
for (const link of downloads.querySelectorAll('a')) {
  const own = link.dataset.os === system;
  link.classList.toggle('primary', own);
  link.textContent = (own ? 'Download for ' : '') + names[link.dataset.os];
  if (own) downloads.prepend(link);
}

// Point the downloads at the files of the latest release. They already go to the releases page, so
// a failed request changes nothing.
fetch('https://api.github.com/repos/rrgmc/mirantepages/releases/latest')
  .then(response => response.ok ? response.json() : Promise.reject(response.status))
  .then(release => {
    for (const link of downloads.querySelectorAll('a')) {
      const asset = release.assets.find(a => a.name.endsWith(link.dataset.file));
      if (asset) link.href = asset.browser_download_url;
    }
    const date = new Date(release.published_at).toLocaleDateString('en-GB',
      { year: 'numeric', month: 'long', day: 'numeric' });
    const version = element('a', release.tag_name.replace(/^v/, 'Version '));
    version.href = release.html_url;
    document.getElementById('release-note').replaceChildren(
      version, `, released ${date}. Free and open source, under the MIT License.`);
  })
  .catch(() => {});
