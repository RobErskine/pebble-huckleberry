// Clay configuration form, opened from the Pebble phone app.
// Read-only v1: we only need an access code (created on the Huckleberry
// dashboard), the dashboard base URL, and an optional child id override.
// The key stays ACCESS_TOKEN: renaming it would break saved settings.
// Values are read back in index.js and used to call GET /api/latest.
module.exports = [
  { type: 'heading', defaultValue: 'Huckleberry' },
  {
    type: 'text',
    defaultValue:
      'Shows your baby’s latest diaper, feeding, sleep and pump. ' +
      'Create an access code on the dashboard and paste it below.',
  },
  {
    type: 'heading',
    size: 4,
    defaultValue: 'Access codes created before December 29, 2026 no longer work',
  },
  {
    type: 'text',
    defaultValue:
      'If yours is older, create a new one and paste it in place of the old one.',
  },
  { type: 'heading', size: 4, defaultValue: 'How to get an access code' },
  {
    type: 'text',
    defaultValue:
      '1. Sign in at huckleberry-dashboard.bfmw-dev.workers.dev<br>' +
      '2. Open “Application access codes”<br>' +
      '3. Choose “Generate access code”<br>' +
      '4. Copy the code (it is shown only once), paste it below, and tap Save',
  },
  {
    type: 'section',
    items: [
      { type: 'heading', defaultValue: 'Connection' },
      {
        type: 'input',
        messageKey: 'ACCESS_TOKEN',
        label: 'Access code',
        defaultValue: '',
        attributes: {
          placeholder: 'Paste code from dashboard',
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
          placeholder: 'Defaults to access code’s child',
          autocapitalize: 'none',
          autocorrect: 'off',
        },
      },
    ],
  },
  { type: 'submit', defaultValue: 'Save' },
];
