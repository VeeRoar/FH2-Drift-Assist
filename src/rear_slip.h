/* FH2 1.0.0.64. The chassis loop starts at owner+0x1550. Its steering
   interface ("body") is owner+0x3a0; steering angles start 24 bytes into
   each wheel. The tire solver saves normalized lateral slip with its sign
   at +0x204, separately from combined slip and the angle in radians.
   Use the existing car reference, without adding any physics callbacks. */
static int rear_slip_ready;
static int verify_rear_slip_layout(void){
    static const struct {unsigned rva,len;unsigned char data[20];} required[]={
        {0x12b68df,7,{0x48,0x8d,0xbb,0x50,0x15,0x00,0x00}},
        {0x12b6b56,8,{0x41,0x80,0xb9,0xa0,0x03,0x00,0x00,0x00}},
        {0x12b41c3,17,{0xc5,0xfa,0x10,0x84,0x24,0x70,0x01,0x00,0x00,0xc5,0xfa,0x11,0x83,0x04,0x02,0x00,0x00}},
        {0x12b420c,7,{0xc6,0x83,0xb1,0x01,0x00,0x00,0x01}},
        {0x12f4562,7,{0xc6,0x81,0xb1,0x01,0x00,0x00,0x00}},
    };
    for(unsigned i=0;i<sizeof(required)/sizeof(required[0]);i++){
        unsigned char bytes[20];
        if(!readmem(base+required[i].rva,bytes,required[i].len) ||
           memcmp(bytes,required[i].data,required[i].len))return 0;
    }
    return 1;
}

/* -1 means no usable layout or owner. Zero means both rear tires are
   airborne. A partial or invalid pair can never produce a tire reading. */
static int rear_contact_pair(unsigned char *body,float *left,float *right){
    *left=*right=-1.f;
    if(!rear_slip_ready)return -1;
    enum { start=0x1b1, end=0x3b4 };
    float slip[2];
    int contacts=0,valid=1;
    for(int side=0;side<2;side++){
        unsigned char row[end-start];
        unsigned int index;
        const unsigned char *wheel=body+0x11b0+(side+2)*0x4b0;
        if(!readmem(wheel+start,row,sizeof(row)))return -1;
        memcpy(&index,row+0x3b0-start,sizeof(index));
        if(index!=(unsigned)(side+2))return -1;
        contacts+=row[0x3a0-start]!=0;
        memcpy(&slip[side],row+0x204-start,sizeof(float));
        if(row[0]!=1 || !isfinite(slip[side]) || fabsf(slip[side])>1000.f)valid=0;
    }
    if(contacts==2 && valid){*left=fabsf(slip[0]);*right=fabsf(slip[1]);}
    return contacts;
}
