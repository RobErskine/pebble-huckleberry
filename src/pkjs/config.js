// Clay configuration form, opened from the Pebble phone app.
// Read-only v1: we only need an access token (minted at the Huckleberry
// dashboard), the dashboard base URL, and an optional child id override.
// Values are read back in index.js and used to call GET /api/latest.
module.exports = [
  { type: 'heading', defaultValue: 'Huckleberry' },
  {
    type: 'text',
    defaultValue:
      'Shows your baby’s latest diaper, feeding, sleep and pump. ' +
      'Log in at the dashboard, create an access token, and paste it below.',
  },
  {
    type: 'section',
    items: [
      { type: 'heading', defaultValue: 'Connection' },
      {
        type: 'input',
        messageKey: 'ACCESS_TOKEN',
        label: 'Access token',
        defaultValue: '',
        attributes: {
          placeholder: 'Paste token from dashboard',
          autocapitalize: 'none',
          autocorrect: 'off',
        },
      },
      {
        type: 'input',
        messageKey: 'BASE_URL',
        label: 'Dashboard URL',
        defaultValue: 'https://huckleberry-dashboard.bfmw-dev.workers.dev',
        attributes: {
          type: 'url',
          autocapitalize: 'none',
          autocorrect: 'off',
        },
      },
      {
        type: 'input',
        messageKey: 'CID',
        label: 'Child ID (optional)',
        defaultValue: '',
        attributes: {
          placeholder: 'Defaults to token’s child',
          autocapitalize: 'none',
          autocorrect: 'off',
        },
      },
    ],
  },
  {
    type: 'text',
    defaultValue:
      'Get a token: open huckleberry-dashboard.bfmw-dev.workers.dev, ' +
      'sign in, then create a token.',
  },
  { type: 'submit', defaultValue: 'Save' },
];
