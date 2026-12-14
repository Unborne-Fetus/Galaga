import scores from './worker.mjs';

// Optional full Galaga hosting. The game and score database share one origin.
// The GitHub Pages build remains static; this worker is not a Pages dependency.
const assets = new Set(['/','/index.html','/galaga.js','/galaga.wasm','/galaga-build.json','/NOTICES.md']);
export default {
  async fetch(request, env) {
    const url = new URL(request.url);
    if (url.pathname === '/api/leaderboard') {
      if (!env.DB) return new Response('Score storage is unavailable.', {status:503});
      return scores.fetch(request,env);
    }
    if (!['GET','HEAD'].includes(request.method)) {
      return new Response('Method not allowed.', {status:405,headers:{allow:'GET, HEAD'}});
    }
    if (url.pathname === '/play' || url.pathname === '/play/') {
      url.pathname='/';
      return Response.redirect(url.href,308);
    }
    if (!assets.has(url.pathname) || !env.ASSETS) return new Response('Not found.',{status:404});
    return env.ASSETS.fetch(request);
  }
};
