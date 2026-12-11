// @ts-check

/** @type {import('@docusaurus/plugin-content-docs').SidebarsConfig} */
const sidebars = {
  docsSidebar: [
    'intro',
    {
      type: 'category',
      label: 'APPS',
      collapsed: false,
      items: [
        'apps/overview',
        'apps/build-an-app',
        'apps/api-reference',
        'apps/performance-and-generation',
        'apps/controller-api',
      ],
    },
    {
      type: 'category',
      label: 'Architecture',
      collapsed: false,
      items: [
        'architecture/overview',
        'architecture/file-map',
        'architecture/main-loop',
      ],
    },
    {
      type: 'category',
      label: 'Core concepts',
      collapsed: false,
      items: [
        'core/modes',
        'core/data-model',
        'core/channels',
      ],
    },
    {
      type: 'category',
      label: 'Audio',
      items: [
        'audio/graph',
        'audio/samples',
        'audio/synths',
        'audio/effects',
      ],
    },
    {
      type: 'category',
      label: 'Subsystems',
      items: [
        'subsystems/ui-leds',
        'subsystems/midi-clock',
        'subsystems/menu',
        'subsystems/sd-storage',
      ],
    },
    {
      type: 'category',
      label: 'Tools',
      collapsed: false,
      items: [
        'tools/overview',
        'tools/sample-converter',
        'tools/simulator',
        'tools/sd-tool',
        'tools/mcp-remote',
        'tools/firmware-loader',
        'tools/color-scheme',
      ],
    },
    {
      type: 'category',
      label: 'Hardware (revJ)',
      collapsed: false,
      items: [
        'hardware/overview',
        'hardware/board-explorer',
        'hardware/connectors',
        'hardware/settings-presets',
        'hardware/power',
        'hardware/firmware-pins',
        'hardware/fabrication',
        'hardware/housing',
      ],
    },
    {
      type: 'category',
      label: 'Contributing',
      items: [
        'contributing/build-setup',
        'contributing/firmware-edits',
        'contributing/memory',
        'contributing/docs-site',
      ],
    },
  ],
};

export default sidebars;
