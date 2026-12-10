// Fetches a file of the plugin, which FetchApiAllowed permits, and reports
// the result in the title.
fetch('./strings.json')
  .then((response) => response.json())
  .then((strings) => { document.title = 'fetched ' + strings.greeting; })
  .catch((error) => { document.title = 'fetch failed ' + error; });
