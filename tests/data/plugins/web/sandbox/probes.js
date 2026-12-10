// Probes of the plugin sandbox. The test calls them with runJavaScript and
// reads what they report in window.results. Every host is under .invalid, so
// nothing would reach the network even if a request got through.
window.results = {};

function report(name, value) {
  window.results[name] = value;
}

window.probeImage = function () {
  const image = new Image();
  image.onload = () => report('image', 'loaded');
  image.onerror = () => report('image', 'blocked');
  image.src = 'https://image.invalid/a.png';
};

window.probeFetch = function () {
  fetch('https://fetch.invalid/').then(() => report('fetch', 'fetched'), () => report('fetch', 'blocked'));
};

window.probeSocket = function () {
  try {
    const socket = new WebSocket('wss://socket.invalid/');
    socket.onopen = () => report('socket', 'open');
    socket.onerror = () => report('socket', 'blocked');
  } catch (e) {
    report('socket', 'blocked');
  }
};

window.probeWorker = function () {
  const worker = new Worker('worker.js');
  worker.onmessage = (event) => report('worker', event.data);
  worker.onerror = () => report('worker', 'worker failed');
};

window.probeServiceWorker = function () {
  if (!('serviceWorker' in navigator)) {
    report('serviceWorker', 'unavailable');
    return;
  }
  navigator.serviceWorker.register('sw.js').then(
    () => report('serviceWorker', 'registered'),
    () => report('serviceWorker', 'refused'));
};

window.probeCode = function () {
  const results = [];
  results.push(window.inlineRan ? 'inline ran' : 'inline refused');
  try {
    eval('1 + 1');
    results.push('eval ran');
  } catch (e) {
    results.push('eval refused');
  }
  try {
    new Function('return 1')();
    results.push('function ran');
  } catch (e) {
    results.push('function refused');
  }
  try {
    // The smallest module: the magic number and version 1.
    new WebAssembly.Module(new Uint8Array([0, 97, 115, 109, 1, 0, 0, 0]));
    results.push('wasm ran');
  } catch (e) {
    results.push('wasm refused');
  }
  report('code', results.join(', '));
};

window.probeWebRtc = function () {
  const names = ['RTCPeerConnection', 'webkitRTCPeerConnection', 'RTCDataChannel'];
  report('webRtc', names.map((name) => name + ' ' + typeof window[name]).join(', '));
  // The known bypass: a new frame's window has its own copy.
  const frame = document.createElement('iframe');
  document.body.appendChild(frame);
  let inFrame;
  try {
    inFrame = typeof frame.contentWindow.RTCPeerConnection;
  } catch (e) {
    inFrame = 'unreachable';
  }
  report('webRtcFrame', inFrame);
};

window.probeOpen = function () {
  const opened = window.open('index.html');
  report('open', opened === null ? 'null' : 'window');
};

window.probePermissions = function () {
  Notification.requestPermission().then((permission) => report('notification', permission));
};

window.probeApi = function () {
  fetch('/_mirante/api.js')
    .then((response) => response.text())
    .then((text) => report('api', text), () => report('api', 'failed'));
};

window.clickLink = function (id) {
  document.getElementById(id).click();
};
