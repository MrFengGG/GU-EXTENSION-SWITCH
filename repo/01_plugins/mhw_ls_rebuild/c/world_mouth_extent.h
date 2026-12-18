/* Half-extents in GU units, sampled on the action clock (60 frames/s). */
static void world_mouth_extent(unsigned blue,float age,float *w,float *h)
{
    if(blue){
        if(age<2){*w=24+age*18; *h=23+age*8;}
        else if(age<6){float t=(age-2)/4; *w=60+65*t; *h=39-7*t;}
        else if(age<16){float t=(16-age)/10; *w=t*(82+43*t); *h=t*(10+22*t);}
        else {*w=0; *h=0;}
    }else{
        if(age<3){*w=34+8*age; *h=24+5*age;}
        else if(age<8){*w=58; *h=39;}
        else if(age<18){float t=(18-age)/10; *w=58*t; *h=39*t;}
        else {*w=0; *h=0;}
    }
}

