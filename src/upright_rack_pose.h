#ifndef EXOLAB_UPRIGHT_RACK_POSE_H
#define EXOLAB_UPRIGHT_RACK_POSE_H

#include <math.h>

static float rack_dot(const float a[3],const float b[3])
{
    return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
}

static int rack_normalize(float axis[3])
{
    const float length2=rack_dot(axis,axis);
    if(!(length2>.0001f && length2<1000.f))return 0;
    float inv=1.f/sqrtf(length2);
    for(unsigned k=0;k<3;++k)axis[k]*=inv;
    return 1;
}

/* The latch geometry is clustered toward +X and +Y in the crate mesh.
 * X points up, Y points right from outside the pod, and -Z faces outward. */
static int rack_upright_basis(const float rack[16],const float node[16],
    const float crate[16],float matrix[3][3])
{
    float up[3]={rack[8],rack[9],rack[10]};
    if(!rack_normalize(up))return 0;
    float outward[3];
    for(unsigned k=0;k<3;++k)outward[k]=crate[12+k]-rack[12+k];
    float lift=rack_dot(outward,up);
    for(unsigned k=0;k<3;++k)outward[k]-=lift*up[k];
    if(!rack_normalize(outward))return 0;
    float right[3]={up[1]*outward[2]-up[2]*outward[1],
        up[2]*outward[0]-up[0]*outward[2],up[0]*outward[1]-up[1]*outward[0]};
    for(unsigned i=0;i<3;++i){
        float parent_axis[3]={node[4*i],node[4*i+1],node[4*i+2]};
        if(!rack_normalize(parent_axis))return 0;
        matrix[i][0]=rack_dot(parent_axis,up);
        matrix[i][1]=rack_dot(parent_axis,right);
        matrix[i][2]=-rack_dot(parent_axis,outward);
    }
    return 1;
}

static int rack_matrix_to_quat(float m[3][3],float q[4])
{
    const float trace=m[0][0]+m[1][1]+m[2][2];
    if(trace>0.f){
        float s=2.f*sqrtf(1.f+trace);
        q[0]=(m[2][1]-m[1][2])/s;
        q[1]=(m[0][2]-m[2][0])/s;
        q[2]=(m[1][0]-m[0][1])/s;
        q[3]=.25f*s;
    }else{
        unsigned i=m[1][1]>m[0][0]?1u:0u;
        if(m[2][2]>m[i][i])i=2;
        const unsigned j=(i+1)%3,k=(i+2)%3;
        float s=2.f*sqrtf(1.f+m[i][i]-m[j][j]-m[k][k]);
        if(!(s>.001f))return 0;
        q[i]=.25f*s;
        q[j]=(m[j][i]+m[i][j])/s;
        q[k]=(m[k][i]+m[i][k])/s;
        q[3]=(m[k][j]-m[j][k])/s;
    }
    return 1;
}

#endif
