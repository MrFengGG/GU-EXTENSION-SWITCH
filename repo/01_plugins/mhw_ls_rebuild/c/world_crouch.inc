/* Common motions 7, 8, 9, 10 and 37 are the sheathed crouch family.
 * Use weapon-private slots so the skeleton sampler keeps the selected pose. */
static uptr world_crouch_layer(void *a,unsigned motion,unsigned flags,
                              float blend,float start,float speed)
{
    unsigned slot=motion==37 ? 47 : motion+36;
    if((byte(a,DRAWN)&1) || !local_guild(a))goto stock;
    void *common_res=(void *)word(a,0xf04);
    void *weapon_res=(void *)word(a,0xf04+5*4);
    if(!common_res || !weapon_res)goto stock;
    void *common=(void *)word(common_res,0x64),*weapon=(void *)word(weapon_res,0x64);
    if(!common || !weapon || u16(common,6)<=motion || u16(weapon,6)<=slot)goto stock;
    const u32 *original=(const u32 *)word(common,8+motion*4);
    u32 *pose=(u32 *)word(weapon,8+slot*4);
    if(!original || !pose || pose[16]!=0x31524357u || pose[1]!=original[1] ||
       !pose[0] || !original[0] || !original[1])goto stock;
    /* The builder preserves descriptor order. Reuse the live GU travel keys
     * and events on each bind in case the common bank has been reloaded. */
    const u32 *travel=(const u32 *)original[0];
    u32 *travel_dest=(u32 *)pose[0];
    if((travel[0]>>8)!=0xff0004u || (travel_dest[0]>>8)!=0xff0004u)goto stock;
    for(unsigned k=0;k<9;++k)travel_dest[k]=travel[k];
    pose[13]=original[13];
    return original_layer(a,0,5000+slot,flags,blend,start,speed);
stock:
    return original_layer(a,0,motion,flags,blend,start,speed);
}
