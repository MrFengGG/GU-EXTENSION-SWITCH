/* Validate full private names at bind. During draw the caller additionally
 * checks the exact resource pointer, so no linear scan of the four ranks. */
static IaiModel *std_iai_model(const char *n, unsigned bind)
{
    unsigned rank=0, pos=20;
    if(n[7]=='l' && n[13]=='r') {
        rank=(unsigned)(n[14]-'0');
        if(!rank || rank>3)return 0;
        pos=19;
    } else if(n[7]!='r' || n[15]!='f')return 0;
    if((unsigned)(n[pos]-'0')>5 || (unsigned)(n[pos+1]-'0')>9)return 0;
    unsigned age=10*(n[pos]-'0')+n[pos+1]-'0';
    unsigned layer=n[16]=='5'&&n[17]=='0'?0:
                   n[16]=='6'&&n[17]=='4'?1:
                   n[16]=='6'&&n[17]=='9'?2:3;
    if(layer>=3 || age>=iai_layers[layer].life)return 0;
    if(bind){
        char plain[]="effect/rise_ls/f50_e00";
        char color[]="effect/lsstd/r1f50_00_p";
        char *path=rank?color:plain;
        if(rank)path[14]=n[14];
        path[16]=n[16];path[17]=n[17];
        path[pos]=n[pos];path[pos+1]=n[pos+1];
        if(!world_resource_path(n,path))return 0;
    }
    return iai_models+rank*92+iai_layers[layer].first_model+age;
}
