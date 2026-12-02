#import "MWMViewController.h"

#include "geometry/point2d.hpp"

#include <string>

namespace osm
{
class EditableMapObject;
}  // namespace osm

@protocol MWMObjectsCategorySelectorDelegate <NSObject>

- (void)reloadObject:(osm::EditableMapObject const &)object;

@end

@interface MWMObjectsCategorySelectorController : MWMViewController

@property (weak, nonatomic) id<MWMObjectsCategorySelectorDelegate> delegate;

- (void)setSelectedCategory:(std::string const &)type;
/// Where the new object is created. Defaults to the viewport center.
- (void)setPosition:(m2::PointD const &)position;

@end
