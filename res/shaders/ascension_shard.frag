#version 330 core
in vec3 facetColor;
out vec4 FragColor;
void main(){
    FragColor=vec4(facetColor,1.);
}
