// The shape of Vite's output: a module entry with a static import, a
// dynamic import, and top-level await.
import { greet } from './dep-C8fLm2Zp.js';

const lazy = await import('./lazy-E1pV5sYc.js');
document.getElementById('app').textContent = greet();
document.title = 'module ' + greet() + ' ' + lazy.name;
