/* In the existing input fixture, emulate the native solve's completed outputs.
   Use distinct numbers on each wheel, channel and tick to expose feedback. */
static void rear_test_data(unsigned mask,float l,float r){
    for(int side=0;side<2;side++){
        unsigned char *wheel=body+0x11b0+(side+2)*0x4b0;
        int index=side+2;
        memcpy(wheel+0x3b0,&index,4);
        wheel[0x3a0]=(mask>>side)&1;
        wheel[0x1b1]=1;
        putf(wheel+0x204,side?r:l);
        putf(wheel+0x25c,12.f); /* combined slip and longitudinal spin are irrelevant */
        putf(wheel+0x1ec,10.f);
    }
}
static void native_tick(float stick,float lateral,float forward){
    putf(body-0x350,lateral);
    putf(body-0x350+8,forward);
    putf(pad+0xa0,stick);putf(manager+0x9810+0xa0,stick);
    unsigned char before[0x40],merged[0x40];
    memcpy(before,pad+0x78,sizeof(before));
    memcpy(merged,manager+0x9810+0x78,sizeof(merged));
    on_input(&early,NULL);
    if(mouse_loaded){
        late(stick,&car);
        assert(axis.xmm[0].f[0]==stick);
    }
    assert(!memcmp(before,pad+0x78,sizeof(before)));
    assert(!memcmp(merged,manager+0x9810+0x78,sizeof(merged)));
}
static void check_native_solve(int frame){
    const float offset=(float)(frame%13)*.002f;
    const float raw[]={.09f+offset,.19f+offset,.11f+offset,.25f+offset};
    float demand[2]={-.1f,.23f};
    memcpy(body+8,demand,8);
    memcpy(body+0x11c8,raw,8);
    memcpy(body+0x1678,raw+2,8);
    solve();
    assert(!memcmp(body+8,demand,8));
    const float weight=fh2_grip_weight;
    if(weight==0){
        assert(!memcmp(body+0x11c8,raw,8));
        assert(!memcmp(body+0x1678,raw+2,8));
    }else{
        float request=manual_state.angle*.01745329252f;
        float angle=fabsf(request);
        float smaller=copysignf(atan2f(sinf(angle),cosf(angle)+.25f*(1.6f/2.6f)*sinf(angle)),request);
        for(int side=0;side<2;side++)for(int channel=0;channel<2;channel++){
            float native=raw[2*side+channel];
            float drift=((request>=0)==side)?request:smaller;
            float got;
            memcpy(&got,body+0x11c8+side*0x4b0+4*channel,4);
            assert(fabsf(got-(native+(drift-native)*weight))<.000003f);
        }
    }
    if(manual_state.valid){
        WheelBinding *n=*wheel_binding((uintptr_t)body);
        assert(n && n->cockpit.valid);
        assert(n->cockpit.left==wheels[0] && n->cockpit.right==wheels[1]);
        float pose=(wheels[0]*wheels[1]<0)?
            (wheels[0]+wheels[1])/(n->limit*.01745329252f)*1.570796327f:expected_cockpit(n->limit);
        check_cockpit(car,pose);
    }
}
static void check_native_grip(void){
    assert(!native_grip_enabled);
    rear_slip_ready=1;
    changed(NULL,"NativeGripSteering",1);
    assert(native_grip_enabled && !manual_state.valid && fh2_grip_weight==0);
    float a,b;
    rear_test_data(3,-.82f,.79f);
    assert(rear_contact_pair(body,&a,&b)==2 && a==.82f && b==.79f);
    rear_test_data(3,-1.f,NAN);
    assert(rear_contact_pair(body,&a,&b)==2 && a==-1 && b==-1);
    rear_test_data(3,-1.f,1.f);
    body[0x11b0+2*0x4b0+0x1b1]=0;
    assert(rear_contact_pair(body,&a,&b)==2 && a==-1 && b==-1);
    body[0x11b0+2*0x4b0+0x3b0]=1;
    assert(rear_contact_pair(body,&a,&b)==-1 && a==-1 && b==-1);
    rear_test_data(1,-1.f,1.f);
    assert(rear_contact_pair(body,&a,&b)==1 && a==-1 && b==-1);
    assemble(body,40,21);
    rear_test_data(3,.04f,.03f);
    native_tick(0,0,0);expect_native();
    native_tick(0,0,0);expect_native();
    for(int sign=-1;sign<=1;sign+=2){
        float inner=sign*47.456f*.01745329252f,outer=sign*34.303f*.01745329252f;
        putf(body+0x11c8,sign<0?inner:outer);
        putf(body+0x1678,sign<0?outer:inner);
        solve();
        assert(wheels[0]==(sign<0?inner:outer) && wheels[1]==(sign<0?outer:inner));
        check_cockpit(car,sign*cockpit_half_turn);
    }
    putf(body+0x11c8,2.f);solve();check_cockpit(car,original_cockpit_angle);
    puts("PASS native Ackermann 47.456 / 34.303 deg on a 40 deg rack: both hand stops, physical wheels unchanged, invalid data rejected");
    for(int path=0;path<2;path++)for(int kit=0;kit<3;kit++){
        mouse_loaded=path;
        int level=kit==0?0:kit+4;
        assemble_car(body,92001,level,53.25f,21.5f);
        assert(!manual_state.valid && fh2_grip_weight==0);
        expect_native(); /* also before the player's first callback */
        rear_test_data(3,-.71f,.85f);
        for(int i=0;i<45;i++){
            /* This body angle would trigger the motion-only fallback. */
            native_tick(i%2?-.95f:.63f,4.f,18.f);
            assert(fh2_grip_weight==0);
            check_native_solve(i);
        }
        assert(manual_state.valid);
        contacts=3;rear_test_data(3,.2f,.25f);
        native_tick(.2f,.1f,18.f);
        assert(fh2_grip_weight==0 && fh2_grip_gate.uneven>0.f);
        check_native_solve(2);
        contacts=4;
        for(int i=0;i<35;i++)native_tick(.2f,.1f,18.f);
        assert(fh2_grip_gate.uneven==0.f);
        rear_test_data(3,-2.3f,2.2f);
        for(int i=0;i<18;i++){
            native_tick(.8f,0,22);check_native_solve(i);
            native_tick(.8f,3,0);check_native_solve(i);
            native_tick(.8f,3,-12);check_native_solve(i);
            assert(fh2_grip_weight==0);
        }
        contacts=2;rear_test_data(0,2.3f,2.2f);
        native_tick(.15f,-9,18);assert(fh2_grip_weight==0);check_native_solve(1);
        contacts=4;rear_test_data(3,-1.65f,-1.5f);
        float prev=0;
        for(int i=0;i<48;i++){
            native_tick(.07f,-9,18);
            assert(fh2_grip_weight>0 && fh2_grip_weight>=prev);
            if(!i)assert(fh2_grip_weight<1);
            prev=fh2_grip_weight;
            check_native_solve(i);
            check_native_solve(i+10); /* a new physics tick under the same input */
        }
        assert(fh2_grip_weight==1 && wheels[0]<-.25f && wheels[1]<-.25f);
        contacts=2;rear_test_data(0,0,0);
        for(int i=0;i<18;i++){
            native_tick(.07f,0,18);assert(fh2_grip_weight==1);check_native_solve(i);
        }
        contacts=4;rear_test_data(3,.1f,.12f);
        for(int i=0;i<45;i++){
            native_tick(.07f,0,18);
            assert(fh2_grip_weight<=prev);
            prev=fh2_grip_weight;
            check_native_solve(i);
        }
        assert(fh2_grip_weight==0);
        rear_slip_ready=0;
        for(int i=0;i<30;i++){native_tick(.07f,9,18);check_native_solve(i);}
        assert(fh2_grip_weight==1);
        rear_slip_ready=1;
        manual_tick=GetTickCount64()-200;
        expect_native();
        native_tick(.3f,0,18);assert(fh2_grip_weight==0);check_native_solve(1);
        rear_test_data(3,1.5f,1.6f);
        native_tick(.3f,9,18);assert(fh2_grip_weight>0);
        sim[0x28]=1;
        native_tick(.3f,9,18);
        assert(!manual_state.valid && fh2_grip_weight==0);expect_native();
        sim[0x28]=0;
    }
    pull_layout=1;
    contacts=4;
    for(int preset=0;preset<2;preset++)
    for(int powered=0;powered<2;powered++){
        street_enabled=preset;
        mouse_loaded=powered;
        assemble_car(body,92001,6,53.25f,21.5f);
        for(int j=0;j<4;j++){
            unsigned char *w=body+0x11b0+j*0x4b0;
            memcpy(w+0x3b0,&j,4);w[0x3a0]=w[0x1b1]=1;
            putf(w+0x1bc,(powered || j>=2)?18.f:0.f);
            putf(w+0x1ec,(powered || j>=2)?.9f:0.f);
            putf(w+0x204,.1f);
        }
        for(int j=0;j<70;j++){
            native_tick(0,0,15.f+.08f*j);check_native_solve(j);
            assert(!fh2_grip_weight && !manual_state.pull.shift);
        }
        assert(manual_state.pull.active==(powered?3:2));
        rear_test_data(3,1.5f,1.5f);
        for(int j=0;j<70;j++){native_tick(.07f,7,20);check_native_solve(j);}
        assert(fh2_grip_weight==1);
        assert(powered ? manual_state.pull.shift<-.5f : manual_state.pull.shift==0);
        body[0x11b0+0x1b1]=0;
        native_tick(.07f,7,20);assert(!manual_state.pull.shift && !manual_state.pull.active);
    }
    assert(manual_state.street);
    street_enabled=0;
    puts("Verified FH2 rack traction paths");
    pull_layout=0;
    /* Missing binding: even a sustained slide must leave the raw axes alone. */
    assemble(body,NAN,0);
    for(int i=0;i<45;i++){native_tick(.4f,11,15);expect_native();}
    changed(NULL,"NativeGripSteering",0);
    assert(!native_grip_enabled && !manual_state.valid && fh2_grip_weight==0);
    assemble(body,74,SLR_FILTERED_LOCK);
    putf(body-0x350,0);putf(body-0x350+8,0);
    putf(body+8,0);putf(body+12,0);
    frames(30,0,0);
    native_tick(.5f,0,18);
    assert(fh2_grip_weight==1 && manual_state.valid);
    check_native_solve(0);
    puts("PASS full-time assist on a straight after switching native grip off");
    puts("PASS FH2 native grip: signed rear fields, pad/merged raw axes, stock/60/74, four native channels, fresh per-tick blend, both cockpit paths, rear airborne, pause, expiry and missing solver");
}
