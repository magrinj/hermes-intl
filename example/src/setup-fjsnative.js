// First import of index.fjsnative.js: FormatJS's native Rust Intl.
global.__demoStart = performance.now();
require('@formatjs/react-native-hermes-intl');
global.__demo = { impl: 'FormatJS native', subtitle: 'native Intl (FormatJS Rust)', color: '#1c7ed6', setupMs: performance.now() - global.__demoStart };
