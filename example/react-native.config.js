const path = require('path');

// Autolink hermes-intl from the repository root, as if it were installed from npm. FJS_NATIVE=1
// builds the -Pfjsnative variant with FormatJS's native package instead.
const off = { platforms: { android: null, ios: null } };
module.exports = {
  dependencies: {
    'hermes-intl': process.env.FJS_NATIVE ? off : { root: path.resolve(__dirname, '..') },
    '@formatjs/react-native-hermes-intl': process.env.FJS_NATIVE ? {} : off,
  },
};
