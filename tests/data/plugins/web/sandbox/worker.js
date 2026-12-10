// A dedicated worker takes its policy from its own reply, and its requests
// reach the profile's interceptor.
fetch('https://worker.invalid/').then(
  () => postMessage('worker fetched'),
  () => postMessage('worker fetch blocked'));
