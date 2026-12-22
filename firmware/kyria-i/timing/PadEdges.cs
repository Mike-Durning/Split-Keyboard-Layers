// SPDX-License-Identifier: GPL-2.0-or-later
using System;
enum Edge { Other, LeftDown, LeftUp, RightDown, RightUp }
sealed class PadEdges {
    public const int Goal=20;
    public int Left,Right,Other;
    int held;
    public bool Neutral {get{return held==0;}}
    public bool Complete {get{return Left>=Goal && Right>=Goal && Neutral;}}
    // Accept an isolated main horizontal or down deflection on the local
    // side, or an isolated attack button on the remote. Keep only source/edge.
    public Edge Consume(byte[] data,int offset){
        if(data[offset]!=7){Other++;return Edge.Other;}
        int x=data[offset+1], y=data[offset+2], buttons=data[offset+7];
        bool clear=(data[offset+3]|data[offset+4]|data[offset+5]|data[offset+6]|data[offset+8])==0;
        int state=-1;
        if(clear && buttons==0 && x==0 && y==0)state=0;
        else if(clear && buttons==0 && ((y==0 && (x==127 || x==129)) || (x==0 && y==127)))state=1;
        else if(clear && buttons==1 && x==0 && y==0)state=2;
        int prev=held;
        held=state;
        if(prev==0 && state==1)return Edge.LeftDown;
        if(prev==0 && state==2)return Edge.RightDown;
        if(state==0 && prev==1){Left++;return Edge.LeftUp;}
        if(state==0 && prev==2){Right++;return Edge.RightUp;}
        Other++;return Edge.Other;
    }
}
