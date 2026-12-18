// The WinterWolf extension for VS Code: it starts `ww dap`, WinterWolf's own debug adapter
// (lib/Debugger), for a launch of type "ww". See docs/debugger.md.
const vscode = require('vscode');

function activate(context) {
  context.subscriptions.push(vscode.debug.registerDebugAdapterDescriptorFactory('ww', {
    createDebugAdapterDescriptor() {
      const ww = vscode.workspace.getConfiguration('winterwolf').get('path') || 'ww';
      return new vscode.DebugAdapterExecutable(ww, ['dap']);
    }
  }));
  // F5 on a .ww file with no launch.json: that file, run.
  context.subscriptions.push(vscode.debug.registerDebugConfigurationProvider('ww', {
    resolveDebugConfiguration(folder, config) {
      if (!config.type && !config.request && !config.name) {
        const editor = vscode.window.activeTextEditor;
        if (editor && editor.document.languageId === 'winterwolf') {
          config.type = 'ww';
          config.name = 'Run this file';
          config.request = 'launch';
          config.program = '${file}';
        }
      }
      if (!config.program) {
        return vscode.window.showInformationMessage('Open a .ww file to debug it, or name one as "program".').then(() => undefined);
      }
      return config;
    }
  }));
}

function deactivate() {}

module.exports = { activate, deactivate };
