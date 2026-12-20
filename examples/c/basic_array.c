#include<oti/oti.h>


int main(){

	oarrm1n3_t x,f;
	onumm1n3_t x0, f0;

	// Create a variable x with real value 3.5
	x = oarrm1n3_ones( 3, 3 );
	f = oarrm1n3_createEmpty( 3, 3 );
	// Set its imaginary direction equal to 1 (static arrays are fixed-(k, p) dense SoA arrays:
	// elements are read and written as onumm1n3_t).
	x0 = oarrm1n3_get_item_ij( &x, 0, 0 );
	x0.e1 = 1.0;
	oarrm1n3_set_item_ij_o( &x0, 0, 0, &x );

	// Evaluate the f = sqrt(x) (element-wise)
	oarrm1n3_sqrt_to(&x,&f);

	// Print f.
	f0 = oarrm1n3_get_item_ij( &f, 0, 0 );
	onumm1n3_print(&f0);

	oarrm1n3_free(&x);
	oarrm1n3_free(&f);

	return 0;

}
