const path = require('path');
const vscode = require('vscode');
const { LanguageClient } = require('vscode-languageclient/node');
let client;
function startClient(context) {
 const serverModule=context.asAbsolutePath(path.join('server.js'));
 const serverOptions={run:{module:serverModule,transport:1},debug:{module:serverModule,transport:1,options:{execArgv:['--nolazy','--inspect=6009']}}};
 const clientOptions={documentSelector:[{scheme:'file',language:'bal'}],synchronize:{fileEvents:vscode.workspace.createFileSystemWatcher('**/*.bal')}};
 client=new LanguageClient('balLanguageServer','BA LANGUAGE Server',serverOptions,clientOptions); return client.start();
}
function activate(context){context.subscriptions.push(vscode.commands.registerCommand('bal.restartLanguageServer',async()=>{if(client) await client.stop(); await startClient(context); vscode.window.showInformationMessage('BA LANGUAGE server restarted.');})); startClient(context);}
async function deactivate(){if(client) await client.stop();}
module.exports={activate,deactivate};
