-(NSString*)pluginRun:(NSString*)action success:(BOOL*)ok {
    NSString *root=NSBundle.mainBundle.resourcePath;
#if defined(__arm64__)
    NSString *python=@"arm64/python/bin/python3.12";
#else
    NSString *python=@"x86_64/python/bin/python3.12";
#endif
    NSTask *task=[NSTask new];
    task.executableURL=[NSURL fileURLWithPath:[root stringByAppendingPathComponent:python]];
    task.arguments=@[@"-I",@"-B",@"-S",[root stringByAppendingPathComponent:@"PluginKit/manage.py"],action];
    task.environment=@{@"HOME":NSHomeDirectory(),@"PATH":@"/usr/bin:/bin",@"LANG":@"en_US.UTF-8"};
    NSPipe *pipe=[NSPipe pipe]; task.standardOutput=pipe;task.standardError=pipe;
    NSError *err=nil; *ok=NO;
    if(![task launchAndReturnError:&err])return err.localizedDescription;
    NSData *data=[pipe.fileHandleForReading readDataToEndOfFile];[task waitUntilExit];*ok=task.terminationStatus==0;
    return [[[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding] stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet]?:@"Errore del gestore locale";
}
-(BOOL)hasChatGPT {
    return [NSWorkspace.sharedWorkspace URLForApplicationWithBundleIdentifier:@"com.openai.codex"]!=nil;
}
-(void)pluginDownload:(id)sender {
    [NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:@"https://chatgpt.com/download/"]];
}
-(NSString*)pluginHelp {
    return @"ChatGPT Desktop · Plus collaudato. Free e Go da verificare. Gemini e Claude non collaudati.\n\nDopo l’installazione o l’aggiornamento riavvia ChatGPT. In Planetary Studio attiva MCP (verde). Apri una nuova chat con @Planetary Studio MCP e chiedi «Esegui ping e leggi lo stato». Scegli le cartelle solo quando servono.";
}
-(void)pluginInfo:(NSString*)title text:(NSString*)body {
    NSAlert *a=[NSAlert new];a.messageText=title;a.informativeText=body;
    [a addButtonWithTitle:@"OK"];
    if(![self hasChatGPT])[a addButtonWithTitle:@"Scarica ChatGPT Desktop…"];
    if([a runModal]==NSAlertSecondButtonReturn)[self pluginDownload:nil];
}
-(void)pluginAction:(NSMenuItem*)item {
    static BOOL pending=NO;if(pending)return;
    NSInteger n=item.tag;NSString *op=@[@"status",@"install",@"update",@"remove"][n];
    BOOL ok=NO;NSString *state=[self pluginRun:@"status" success:&ok];
    BOOL chat=[self hasChatGPT];
    NSString *info=[NSString stringWithFormat:@"Planetary Studio MCP · %@\nChatGPT Desktop · %@\n\n%@",state,chat?@"rilevato":@"non rilevato",[self pluginHelp]];
    if(!ok||!n||(!chat&&n!=3)){[self pluginInfo:@"Stato del plugin" text:info];return;}
    NSAlert *a=[NSAlert new];a.messageText=item.title;
    NSString *plan=n==3?@"Rimuove il plugin, la sua cache e la registrazione locale. Riavvia ChatGPT dopo la rimozione.":@"Scrive o aggiorna il plugin 1.0.0, la skill, l’icona e il runtime incluso nella sorgente e nella cache. Abilita la voce locale in ChatGPT.";
    a.informativeText=[NSString stringWithFormat:@"Planetary Studio MCP · %@\n\n%@\n\nModifica solo la voce Planetary in ~/.agents/plugins/marketplace.json e ~/.codex/config.toml e le copie in ~/.codex/plugins. Backup privato in Libreria → Application Support → Planetary Studio → Plugin Backups. Nessun permesso viene concesso.\n\nLascia aperta la candidata fino al termine.",state,plan];
    [a addButtonWithTitle:@"Annulla"];[a addButtonWithTitle:@[@"",@"Installa",@"Aggiorna",@"Disinstalla"][n]];
    if([a runModal]!=NSAlertSecondButtonReturn)return;
    pending=YES;NSString *label=item.title;item.title=@"Operazione in corso…";
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
        BOOL success=NO;NSString *msg=[self pluginRun:op success:&success];
        dispatch_async(dispatch_get_main_queue(),^{
            pending=NO;item.title=label;
            [self pluginInfo:success?@"Operazione completata":@"Controlla lo stato del plugin" text:success?[msg stringByAppendingFormat:@"\n\n%@",n==3?@"Riavvia ChatGPT per completare la rimozione.":[self pluginHelp]]:msg];
        });
    });
}
